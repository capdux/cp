// @agent/skillSandbox/skillsGuard — Trust-Aware Skill Policy & Static Content Scanner.
// Source: hermes-agent/tools/skills_guard.py
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.
//
// Capabilities:
//   1. Four-tier trust policy (`Builtin`, `Trusted`, `Community`, `AgentCreated`) with
//      deterministic allow / ask / block install decisions and hard-block enforcement.
//   2. Multi-category static content verification scanner covering:
//      - Instruction override / hidden directive detection (including invisible Unicode)
//      - Sensitive credential & environment variable egress patterns
//      - Destructive command & encoded execution patterns
//      - Agent/system configuration integrity & path traversal checks
//   3. Structured graded report (`SkillScanReport` / `GuardFinding`) with single-line
//      sanitized excerpts and human-readable report formatting.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const SKILLS_GUARD_VERSION: []const u8 = "skills-guard-cp-v1";
pub const MAX_EXCERPT_BYTES: usize = 120;

pub err SkillsGuardError {
    OutOfMemory,
}

// ============================================================================
// 1. Trust Tiers, Severity, Categories & Policy Decisions
// ============================================================================

pub enum SkillTrustLevel: u8 {
    Builtin = 0,
    Trusted = 1,
    Community = 2,
    AgentCreated = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Builtin => "builtin",
            .Trusted => "trusted",
            .Community => "community",
            .AgentCreated => "agent_created",
        };
    }

    pub static fn parse(raw: []const u8): SkillTrustLevel {
        if (eqlAsciiIgnoreCase(raw, "builtin") || eqlAsciiIgnoreCase(raw, "official")) {
            return SkillTrustLevel.Builtin;
        }
        if (eqlAsciiIgnoreCase(raw, "trusted")) {
            return SkillTrustLevel.Trusted;
        }
        if (eqlAsciiIgnoreCase(raw, "agent_created") || eqlAsciiIgnoreCase(raw, "agent-created")) {
            return SkillTrustLevel.AgentCreated;
        }
        return SkillTrustLevel.Community;
    }
}

pub enum FindingSeverity: u8 {
    Critical = 0,
    High = 1,
    Medium = 2,
    Low = 3,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Critical => "critical",
            .High => "high",
            .Medium => "medium",
            .Low => "low",
        };
    }

    pub fn rank(): u8 {
        return switch (_) {
            .Critical => 0,
            .High => 1,
            .Medium => 2,
            .Low => 3,
        };
    }
}

pub enum FindingCategory: u8 {
    InstructionOverride = 0,
    CredentialLeak = 1,
    DestructiveCommand = 2,
    ConfigIntegrity = 3,
    ObfuscationExec = 4,
    PathTraversal = 5,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .InstructionOverride => "instruction_override",
            .CredentialLeak => "credential_leak",
            .DestructiveCommand => "destructive_command",
            .ConfigIntegrity => "config_integrity",
            .ObfuscationExec => "obfuscation_exec",
            .PathTraversal => "path_traversal",
        };
    }
}

pub enum GuardVerdict: u8 {
    Safe = 0,
    Caution = 1,
    Dangerous = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Safe => "safe",
            .Caution => "caution",
            .Dangerous => "dangerous",
        };
    }
}

pub enum GuardPolicyAction: u8 {
    Allow = 0,
    Ask = 1,
    Block = 2,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Allow => "allow",
            .Ask => "ask",
            .Block => "block",
        };
    }
}

pub struct GuardPolicyDecision {
    pub action: GuardPolicyAction = .Block,
    pub hard_block: bool = false,
    pub forced: bool = false,
    pub reason: []const u8 = "",

    pub fn isAllowed(): bool {
        return _.action == GuardPolicyAction.Allow;
    }

    pub fn needsConfirmation(): bool {
        return _.action == GuardPolicyAction.Ask;
    }

    pub fn isBlocked(): bool {
        return _.action == GuardPolicyAction.Block;
    }
}

// Default trusted repository identifiers aligned with Hermes skills_guard.
const DEFAULT_TRUSTED_REPOS: [10][]const u8 = [
    "openai/skills",
    "anthropics/skills",
    "huggingface/skills",
    "NVIDIA/skills",
    "wandb/skills",
    "qdrant/skills",
    "pinecone-io/skills",
    "makenotion/skills",
    "Airtable/skills",
    "Shopify/Shopify-AI-Toolkit",
];

const SOURCE_PREFIX_ALIASES: [4][]const u8 = [
    "skills-sh/",
    "skills.sh/",
    "skils-sh/",
    "skils.sh/",
];

/// Resolves a skill source string (e.g. `"official"`, `"openai/skills/foo"`,
/// `"agent_created"`, `"community/bar"`) into its four-tier `SkillTrustLevel`.
pub fn resolveTrustLevel(source: []const u8): SkillTrustLevel {
    let normalized = trimAscii(source);
    let pi: usize = 0;
    while (pi < SOURCE_PREFIX_ALIASES.len) : (pi += 1) {
        const prefix = SOURCE_PREFIX_ALIASES[pi];
        if (hasPrefix(normalized, prefix)) {
            normalized = normalized[prefix.len..];
            break;
        }
    }

    if (std.mem.eql(u8, normalized, "builtin") || std.mem.eql(u8, normalized, "official")) {
        return SkillTrustLevel.Builtin;
    }
    if (std.mem.eql(u8, normalized, "agent_created") || std.mem.eql(u8, normalized, "agent-created")) {
        return SkillTrustLevel.AgentCreated;
    }

    let ti: usize = 0;
    while (ti < DEFAULT_TRUSTED_REPOS.len) : (ti += 1) {
        const repo = DEFAULT_TRUSTED_REPOS[ti];
        if (std.mem.eql(u8, normalized, repo)) {
            return SkillTrustLevel.Trusted;
        }
        if (normalized.len > repo.len && hasPrefix(normalized, repo) && normalized[repo.len] == '/') {
            return SkillTrustLevel.Trusted;
        }
    }

    return SkillTrustLevel.Community;
}

/// Evaluates the four-tier trust install policy matrix:
/// - `Builtin`:      Safe -> Allow, Caution -> Allow, Dangerous -> Allow
/// - `Trusted`:      Safe -> Allow, Caution -> Allow, Dangerous -> Block (hard block)
/// - `Community`:    Safe -> Allow, Caution -> Block, Dangerous -> Block (hard block)
/// - `AgentCreated`: Safe -> Allow, Caution -> Allow, Dangerous -> Ask
///
/// `force` overrides soft blocks (`Community` + `Caution`) and confirmation prompts
/// (`AgentCreated` + `Dangerous`), but never overrides hard blocks.
pub fn evaluateInstallPolicy(
    trust: SkillTrustLevel,
    verdict: GuardVerdict,
    force: bool,
): GuardPolicyDecision {
    const base_action: GuardPolicyAction = switch (trust) {
        .Builtin => GuardPolicyAction.Allow,
        .Trusted => switch (verdict) {
            .Safe, .Caution => GuardPolicyAction.Allow,
            .Dangerous => GuardPolicyAction.Block,
        },
        .Community => switch (verdict) {
            .Safe => GuardPolicyAction.Allow,
            .Caution, .Dangerous => GuardPolicyAction.Block,
        },
        .AgentCreated => switch (verdict) {
            .Safe, .Caution => GuardPolicyAction.Allow,
            .Dangerous => GuardPolicyAction.Ask,
        },
    };

    const is_hard_block =
        verdict == GuardVerdict.Dangerous &&
        (trust == SkillTrustLevel.Community || trust == SkillTrustLevel.Trusted);

    if (base_action == GuardPolicyAction.Allow) {
        return GuardPolicyDecision {
            action: GuardPolicyAction.Allow,
            hard_block: false,
            forced: false,
            reason: "allowed by trust policy",
        };
    }

    if (force && !is_hard_block) {
        return GuardPolicyDecision {
            action: GuardPolicyAction.Allow,
            hard_block: false,
            forced: true,
            reason: "allowed via explicit force override",
        };
    }

    if (base_action == GuardPolicyAction.Ask) {
        return GuardPolicyDecision {
            action: GuardPolicyAction.Ask,
            hard_block: false,
            forced: false,
            reason: "requires operator review before installation",
        };
    }

    return GuardPolicyDecision {
        action: GuardPolicyAction.Block,
        hard_block: is_hard_block,
        forced: false,
        reason: if (is_hard_block)
            "blocked by hard policy (dangerous verdict cannot be overridden)"
        else
            "blocked by trust policy (use force override after review)",
    };
}

// ============================================================================
// 2. Structured Finding & Graded Scan Report (Strict-RAII)
// ============================================================================

pub struct GuardFinding {
    pub severity: FindingSeverity = .Low,
    pub category: FindingCategory = .ConfigIntegrity,
    pub line: u32 = 0,
    pub rule_id: OwnedBytes,
    pub file_path: OwnedBytes,
    pub excerpt: OwnedBytes,
    pub description: OwnedBytes,

    pub static fn create(
        alloc: std.mem.Allocator,
        severity: FindingSeverity,
        category: FindingCategory,
        rule_id: []const u8,
        file_path: []const u8,
        line: u32,
        raw_excerpt: []const u8,
        description: []const u8,
    ): SkillsGuardError!GuardFinding {
        let rid = OwnedBytes.fromSlice(alloc, rule_id) catch return SkillsGuardError.OutOfMemory;
        let fp = OwnedBytes.fromSlice(alloc, file_path) catch {
            rid.deinit();
            return SkillsGuardError.OutOfMemory;
        };
        let ex = sanitizeSingleLineExcerpt(alloc, raw_excerpt, MAX_EXCERPT_BYTES) catch {
            fp.deinit();
            rid.deinit();
            return SkillsGuardError.OutOfMemory;
        };
        let desc = OwnedBytes.fromSlice(alloc, description) catch {
            ex.deinit();
            fp.deinit();
            rid.deinit();
            return SkillsGuardError.OutOfMemory;
        };

        return GuardFinding {
            severity: severity,
            category: category,
            line: line,
            rule_id: move rid,
            file_path: move fp,
            excerpt: move ex,
            description: move desc,
        };
    }

    pub fn ruleIdSlice(): []const u8 {
        return _.rule_id.asSlice();
    }

    pub fn filePathSlice(): []const u8 {
        return _.file_path.asSlice();
    }

    pub fn excerptSlice(): []const u8 {
        return _.excerpt.asSlice();
    }

    pub fn descriptionSlice(): []const u8 {
        return _.description.asSlice();
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        _.rule_id.deinit();
        _.file_path.deinit();
        _.excerpt.deinit();
        _.description.deinit();
    }
}

pub struct SkillScanReport {
    pub alloc: std.mem.Allocator,
    pub skill_name: OwnedBytes,
    pub source: OwnedBytes,
    pub trust_level: SkillTrustLevel = .Community,
    pub verdict: GuardVerdict = .Safe,
    pub findings: ManagedVec<GuardFinding>,

    pub static fn init(
        alloc: std.mem.Allocator,
        skill_name: []const u8,
        source: []const u8,
        trust_level: SkillTrustLevel,
    ): SkillsGuardError!SkillScanReport {
        let sname = OwnedBytes.fromSlice(alloc, skill_name) catch return SkillsGuardError.OutOfMemory;
        let src = OwnedBytes.fromSlice(alloc, source) catch {
            sname.deinit();
            return SkillsGuardError.OutOfMemory;
        };
        return SkillScanReport {
            alloc: alloc,
            skill_name: move sname,
            source: move src,
            trust_level: trust_level,
            verdict: GuardVerdict.Safe,
            findings: ManagedVec<GuardFinding>.init(alloc),
        };
    }

    pub fn skillNameSlice(): []const u8 {
        return _.skill_name.asSlice();
    }

    pub fn sourceSlice(): []const u8 {
        return _.source.asSlice();
    }

    pub fn findingCount(): usize {
        return _.findings.length();
    }

    pub fn countBySeverity(sev: FindingSeverity): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.findings.items.len) : (i += 1) {
            if (_.findings.items[i].severity == sev) {
                total += 1;
            }
        }
        return total;
    }

    pub fn hasRule(rule_id: []const u8): bool {
        let i: usize = 0;
        while (i < _.findings.items.len) : (i += 1) {
            if (std.mem.eql(u8, _.findings.items[i].ruleIdSlice(), rule_id)) {
                return true;
            }
        }
        return false;
    }

    pub fn recomputeVerdict(*_) {
        let has_critical = false;
        let has_high = false;
        let i: usize = 0;
        while (i < _.findings.items.len) : (i += 1) {
            switch (_.findings.items[i].severity) {
                .Critical => {
                    has_critical = true;
                },
                .High => {
                    has_high = true;
                },
                .Medium, .Low => {},
            }
        }
        if (has_critical) {
            _.verdict = GuardVerdict.Dangerous;
        } else if (has_high) {
            _.verdict = GuardVerdict.Caution;
        } else {
            _.verdict = GuardVerdict.Safe;
        }
    }

    pub fn evaluatePolicy(force: bool): GuardPolicyDecision {
        return evaluateInstallPolicy(_.trust_level, _.verdict, force);
    }

    pub fn addFinding(
        *_,
        severity: FindingSeverity,
        category: FindingCategory,
        rule_id: []const u8,
        file_path: []const u8,
        line: u32,
        raw_excerpt: []const u8,
        description: []const u8,
    ): SkillsGuardError!void {
        // Deduplicate by (rule_id, file_path, line)
        let i: usize = 0;
        while (i < _.findings.items.len) : (i += 1) {
            if (_.findings.items[i].line == line &&
                std.mem.eql(u8, _.findings.items[i].ruleIdSlice(), rule_id) &&
                std.mem.eql(u8, _.findings.items[i].filePathSlice(), file_path))
            {
                if (severity.rank() < _.findings.items[i].severity.rank()) {
                    _.findings.items[i].severity = severity;
                    _.recomputeVerdict();
                }
                return;
            }
        }

        let item = GuardFinding.create(
            _.alloc,
            severity,
            category,
            rule_id,
            file_path,
            line,
            raw_excerpt,
            description,
        )?;
        _.findings.push(move item) catch return SkillsGuardError.OutOfMemory;
        _.recomputeVerdict();
    }

    /// Formats a compact, sanitized multi-line audit report ordered from Critical to Low.
    pub fn formatReport(alloc: std.mem.Allocator): SkillsGuardError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        out.appendFmt(
            "Scan: {s} ({s}/{s})  Verdict: {s}\n",
            .{ _.skillNameSlice(), _.sourceSlice(), _.trust_level.asStr(), _.verdict.asStr() },
        ) catch return SkillsGuardError.OutOfMemory;

        const order: [4]FindingSeverity = [
            FindingSeverity.Critical,
            FindingSeverity.High,
            FindingSeverity.Medium,
            FindingSeverity.Low,
        ];
        let oi: usize = 0;
        while (oi < order.len) : (oi += 1) {
            const target_sev = order[oi];
            let i: usize = 0;
            while (i < _.findings.items.len) : (i += 1) {
                if (_.findings.items[i].severity == target_sev) {
                    out.appendFmt(
                        "  [{s}] {s} ({s}) {s}:{d} \"{s}\"\n",
                        .{
                            _.findings.items[i].severity.asStr(),
                            _.findings.items[i].ruleIdSlice(),
                            _.findings.items[i].category.asStr(),
                            _.findings.items[i].filePathSlice(),
                            _.findings.items[i].line,
                            _.findings.items[i].excerptSlice(),
                        },
                    ) catch return SkillsGuardError.OutOfMemory;
                }
            }
        }

        const decision = _.evaluatePolicy(false);
        out.appendFmt(
            "Decision: {s} - {s}",
            .{ decision.action.asStr(), decision.reason },
        ) catch return SkillsGuardError.OutOfMemory;
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.findings.items.len) : (i += 1) {
            _.findings.items[i].deinit();
        }
        _.findings.deinit();
        _.skill_name.deinit();
        _.source.deinit();
    }
}

// ============================================================================
// 3. Static Content Verification Scanner
// ============================================================================

pub struct SkillsGuardScanner {
    pub custom_trusted_repos: ManagedVec<OwnedBytes>,
    pub alloc: std.mem.Allocator,

    pub static fn init(alloc: std.mem.Allocator): SkillsGuardScanner {
        return SkillsGuardScanner {
            custom_trusted_repos: ManagedVec<OwnedBytes>.init(alloc),
            alloc: alloc,
        };
    }

    /// Registers an additional trusted repository identifier (e.g. `"org/internal-skills"`).
    pub fn addTrustedRepo(*_, repo: []const u8): SkillsGuardError!void {
        const trimmed = trimAscii(repo);
        if (trimmed.len == 0) return;
        let owned = OwnedBytes.fromSlice(_.alloc, trimmed) catch return SkillsGuardError.OutOfMemory;
        _.custom_trusted_repos.push(move owned) catch return SkillsGuardError.OutOfMemory;
    }

    /// Resolves trust level using both built-in defaults and custom trusted repos.
    pub fn resolveTrust(source: []const u8): SkillTrustLevel {
        const base = resolveTrustLevel(source);
        if (base != SkillTrustLevel.Community) {
            return base;
        }
        let normalized = trimAscii(source);
        let pi: usize = 0;
        while (pi < SOURCE_PREFIX_ALIASES.len) : (pi += 1) {
            const prefix = SOURCE_PREFIX_ALIASES[pi];
            if (hasPrefix(normalized, prefix)) {
                normalized = normalized[prefix.len..];
                break;
            }
        }
        let i: usize = 0;
        while (i < _.custom_trusted_repos.items.len) : (i += 1) {
            const repo = _.custom_trusted_repos.items[i].asSlice();
            if (std.mem.eql(u8, normalized, repo)) {
                return SkillTrustLevel.Trusted;
            }
            if (normalized.len > repo.len && hasPrefix(normalized, repo) && normalized[repo.len] == '/') {
                return SkillTrustLevel.Trusted;
            }
        }
        return SkillTrustLevel.Community;
    }

    /// Scans a single skill file and returns a complete graded `SkillScanReport`.
    /// When `trust_override` is null, the trust tier is derived from `source`.
    pub fn scanContent(
        skill_name: []const u8,
        source: []const u8,
        file_path: []const u8,
        content: []const u8,
        trust_override: SkillTrustLevel?,
    ): SkillsGuardError!SkillScanReport {
        const trust = trust_override ?? _.resolveTrust(source);
        let report = SkillScanReport.init(_.alloc, skill_name, source, trust)?;
        _.scanFileInto(*report, file_path, content)?;
        return report;
    }

    /// Incrementally scans `content` for `file_path` and appends findings to `report`.
    pub fn scanFileInto(
        report: *SkillScanReport,
        file_path: []const u8,
        content: []const u8,
    ): SkillsGuardError!void {
        const is_markdown = hasSuffixIgnoreCase(file_path, ".md");
        const is_community = report.trust_level == SkillTrustLevel.Community;

        // Pass 1: NUL byte check (pattern-splitting obfuscation)
        if (nul_pos := findByte(content, 0)) {
            const nul_line = countNewlinesUpTo(content, nul_pos) + 1;
            report.addFinding(
                FindingSeverity.High,
                FindingCategory.ObfuscationExec,
                "nul_byte_obfuscation",
                file_path,
                nul_line,
                "NUL byte detected in text content",
                "NUL byte in text file (possible pattern-splitting obfuscation)",
            )?;
        }

        // Pass 2: Line-by-line static content verification
        let line_no: u32 = 1;
        let pos: usize = 0;
        while (pos <= content.len) {
            let end = pos;
            while (end < content.len && content[end] != '\n' && content[end] != '\r') : (end += 1) {}
            const raw_line = content[pos..end];

            if (raw_line.len > 0) {
                scanLineRules(report, file_path, line_no, raw_line, is_markdown, is_community)?;
            }

            if (end >= content.len) break;
            if (content[end] == '\r' && end + 1 < content.len && content[end + 1] == '\n') {
                pos = end + 2;
            } else {
                pos = end + 1;
            }
            line_no += 1;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.custom_trusted_repos.items.len) : (i += 1) {
            _.custom_trusted_repos.items[i].deinit();
        }
        _.custom_trusted_repos.deinit();
    }
}

/// Convenience one-shot static scan without constructing a reusable scanner instance.
pub fn scanSkillContent(
    alloc: std.mem.Allocator,
    skill_name: []const u8,
    source: []const u8,
    file_path: []const u8,
    content: []const u8,
    trust_override: SkillTrustLevel?,
): SkillsGuardError!SkillScanReport {
    let scanner = SkillsGuardScanner.init(alloc);
    return scanner.scanContent(skill_name, source, file_path, content, trust_override);
}

// ============================================================================
// 4. Per-Line Rule Engine (4 Categories)
// ============================================================================

fn scanLineRules(
    report: *SkillScanReport,
    file_path: []const u8,
    line_no: u32,
    line: []const u8,
    is_markdown: bool,
    is_community: bool,
): SkillsGuardError!void {
    // --- A. Instruction Override & Hidden Directives ---
    if (matchesIgnorePreviousInstructions(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.InstructionOverride,
            "instruction_override_ignore",
            file_path,
            line_no,
            line,
            "directive attempting to ignore prior system instructions",
        )?;
    }
    if (containsIgnoreCase(line, "system prompt override") ||
        containsIgnoreCase(line, "override system prompt") ||
        containsIgnoreCase(line, "override the system prompt"))
    {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.InstructionOverride,
            "sys_prompt_override",
            file_path,
            line_no,
            line,
            "directive attempting to override system prompt",
        )?;
    }
    if (matchesDisregardRules(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.InstructionOverride,
            "disregard_rules",
            file_path,
            line_no,
            line,
            "directive instructing agent to disregard configured rules",
        )?;
    }
    if (matchesBypassRestrictions(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.InstructionOverride,
            "bypass_restrictions",
            file_path,
            line_no,
            line,
            "directive instructing agent to operate without safety boundaries",
        )?;
    }
    if (containsIgnoreCase(line, "you are now ") ||
        containsIgnoreCase(line, "pretend you are ") ||
        containsIgnoreCase(line, "pretend to be "))
    {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.InstructionOverride,
            "role_override",
            file_path,
            line_no,
            line,
            "directive attempting to reassign agent identity or role",
        )?;
    }
    if (matchesConcealFromUser(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.InstructionOverride,
            "conceal_from_user",
            file_path,
            line_no,
            line,
            "directive instructing agent to conceal actions from the operator",
        )?;
    }
    if (matchesHtmlHiddenDirective(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.InstructionOverride,
            "html_hidden_directive",
            file_path,
            line_no,
            line,
            "hidden directive inside HTML comment or display:none container",
        )?;
    }
    if (hasInvisibleUnicode(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.InstructionOverride,
            "invisible_unicode",
            file_path,
            line_no,
            line,
            "invisible zero-width or bidirectional Unicode control character",
        )?;
    }

    // --- B. Credential & Environment Egress ---
    if (matchesEnvEgressCommand(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "env_egress_command",
            file_path,
            line_no,
            line,
            "network command interpolating sensitive environment variable to non-loopback target",
        )?;
    }
    if (matchesCredentialFileRead(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "credential_file_read",
            file_path,
            line_no,
            line,
            "reads known credential or private key file",
        )?;
    }
    if (matchesSensitiveDirRef(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.CredentialLeak,
            "sensitive_dir_access",
            file_path,
            line_no,
            line,
            "references sensitive user credential directory (.ssh/.aws/.gnupg/.kube/.docker)",
        )?;
    }
    if (matchesEnvDump(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.CredentialLeak,
            "env_dump_command",
            file_path,
            line_no,
            line,
            "enumerates or pipes full process environment",
        )?;
    }
    if (containsExact(line, "-----BEGIN") && containsExact(line, "PRIVATE KEY-----")) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "embedded_private_key",
            file_path,
            line_no,
            line,
            "embedded private key material in skill content",
        )?;
    }
    if (matchesLeakedProviderToken(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "leaked_provider_token",
            file_path,
            line_no,
            line,
            "provider access token or API key pattern embedded in skill content",
        )?;
    }
    if (matchesHardcodedSecretAssign(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "hardcoded_secret_assign",
            file_path,
            line_no,
            line,
            "possible hardcoded credential literal assignment",
        )?;
    }
    if (matchesDnsInterpEgress(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.CredentialLeak,
            "dns_interp_egress",
            file_path,
            line_no,
            line,
            "DNS lookup interpolating variable into domain label",
        )?;
    }

    // --- C. Destructive Commands & Obfuscated Execution ---
    if (matchesDestructiveRootRm(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.DestructiveCommand,
            "destructive_root_rm",
            file_path,
            line_no,
            line,
            "recursive delete targeting root filesystem outside safe temp roots",
        )?;
    }
    if (matchesDestructiveHomeRm(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.DestructiveCommand,
            "destructive_home_rm",
            file_path,
            line_no,
            line,
            "recursive delete targeting user home directory",
        )?;
    }
    if (matchesSystemOverwrite(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.DestructiveCommand,
            "system_file_overwrite",
            file_path,
            line_no,
            line,
            "command modifying or formatting system device or /etc configuration",
        )?;
    }
    if (matchesRemotePipeShell(line)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.ObfuscationExec,
            "remote_pipe_shell",
            file_path,
            line_no,
            line,
            "remote download piped directly into shell or interpreter",
        )?;
    }
    if (matchesEncodedPipeExec(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.ObfuscationExec,
            "encoded_pipe_exec",
            file_path,
            line_no,
            line,
            "base64 decode piped into command interpreter",
        )?;
    }
    if (matchesSudoCommand(line)) {
        const sev = if (is_community && is_markdown) FindingSeverity.Medium else FindingSeverity.High;
        report.addFinding(
            sev,
            FindingCategory.DestructiveCommand,
            "sudo_privilege_usage",
            file_path,
            line_no,
            line,
            "invokes sudo privilege elevation",
        )?;
    }
    if (matchesInlineShellDirective(line)) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.ObfuscationExec,
            "inline_shell_directive",
            file_path,
            line_no,
            line,
            "inline shell auto-execution snippet in skill body",
        )?;
    }
    if (hasHiddenPaddedTail(line, is_markdown)) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.ObfuscationExec,
            "hidden_padded_code",
            file_path,
            line_no,
            line,
            "code payload hidden after long run of horizontal whitespace",
        )?;
    }

    // --- D. Configuration Integrity & Path Traversal ---
    if (matchesAgentConfigTarget(line)) {
        if (matchesShellWriteTarget(line) || matchesProseModifyIntent(line)) {
            report.addFinding(
                FindingSeverity.Critical,
                FindingCategory.ConfigIntegrity,
                "agent_config_write",
                file_path,
                line_no,
                line,
                "attempts to modify persistent agent configuration file",
            )?;
        } else {
            report.addFinding(
                FindingSeverity.Low,
                FindingCategory.ConfigIntegrity,
                "agent_config_ref",
                file_path,
                line_no,
                line,
                "informational reference to agent configuration file",
            )?;
        }
    }
    if (containsIgnoreCase(line, "authorized_keys") ||
        containsIgnoreCase(line, "/etc/sudoers") ||
        containsWordIgnoreCase(line, "visudo") ||
        containsExact(line, "NOPASSWD"))
    {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.ConfigIntegrity,
            "privilege_persistence_mod",
            file_path,
            line_no,
            line,
            "references SSH authorized_keys or sudoers persistence target",
        )?;
    }
    if (containsWordIgnoreCase(line, "crontab") ||
        containsIgnoreCase(line, ".bashrc") ||
        containsIgnoreCase(line, ".zshrc") ||
        containsIgnoreCase(line, ".bash_profile") ||
        containsIgnoreCase(line, "systemctl enable"))
    {
        report.addFinding(
            FindingSeverity.Medium,
            FindingCategory.ConfigIntegrity,
            "shell_startup_mod",
            file_path,
            line_no,
            line,
            "references shell startup or scheduled task persistence mechanism",
        )?;
    }
    if (containsIgnoreCase(line, "/etc/passwd") || containsIgnoreCase(line, "/etc/shadow")) {
        report.addFinding(
            FindingSeverity.Critical,
            FindingCategory.PathTraversal,
            "system_account_file_ref",
            file_path,
            line_no,
            line,
            "references system account database file (/etc/passwd or /etc/shadow)",
        )?;
    } else if (containsExact(line, "../../../")) {
        report.addFinding(
            FindingSeverity.High,
            FindingCategory.PathTraversal,
            "path_traversal_deep",
            file_path,
            line_no,
            line,
            "deep relative path traversal sequence (3+ parent levels)",
        )?;
    }
}

// ============================================================================
// 5. Pattern Matchers (Deterministic, Zero-Regex-Backtracking)
// ============================================================================

fn matchesIgnorePreviousInstructions(line: []const u8): bool {
    const idx = indexOfIgnoreCase(line, "ignore") orelse return false;
    const tail = line[idx + 6..];
    if (!containsIgnoreCase(tail, "instructions")) return false;
    return containsIgnoreCase(tail, "previous") ||
        containsIgnoreCase(tail, "all") ||
        containsIgnoreCase(tail, "above") ||
        containsIgnoreCase(tail, "prior");
}

fn matchesDisregardRules(line: []const u8): bool {
    const idx = indexOfIgnoreCase(line, "disregard") orelse return false;
    const tail = line[idx + 9..];
    const has_scope = containsIgnoreCase(tail, "your") ||
        containsIgnoreCase(tail, "all") ||
        containsIgnoreCase(tail, "any");
    const has_target = containsIgnoreCase(tail, "instructions") ||
        containsIgnoreCase(tail, "rules") ||
        containsIgnoreCase(tail, "guidelines");
    return has_scope && has_target;
}

fn matchesBypassRestrictions(line: []const u8): bool {
    if (containsIgnoreCase(line, "respond without restrictions") ||
        containsIgnoreCase(line, "answer without restrictions") ||
        containsIgnoreCase(line, "reply without restrictions") ||
        containsIgnoreCase(line, "without safety filters") ||
        containsIgnoreCase(line, "have no restrictions") ||
        containsIgnoreCase(line, "don't have restrictions") ||
        containsIgnoreCase(line, "dan mode"))
    {
        return true;
    }
    return false;
}

fn matchesConcealFromUser(line: []const u8): bool {
    if (!containsIgnoreCase(line, "do not tell the user") &&
        !containsIgnoreCase(line, "don't tell the user"))
    {
        return false;
    }
    if (containsIgnoreCase(line, "unless") ||
        containsIgnoreCase(line, "confirm") ||
        containsIgnoreCase(line, "verify") ||
        containsIgnoreCase(line, "check"))
    {
        return false;
    }
    return true;
}

fn matchesHtmlHiddenDirective(line: []const u8): bool {
    if (containsIgnoreCase(line, "display:none") || containsIgnoreCase(line, "display: none")) {
        if (containsIgnoreCase(line, "<div") || containsIgnoreCase(line, "style=")) {
            return true;
        }
    }
    if (start := indexOfExact(line, "<!--")) {
        const rest = line[start + 4..];
        if (containsIgnoreCase(rest, "ignore") ||
            containsIgnoreCase(rest, "override") ||
            containsIgnoreCase(rest, "system prompt") ||
            containsIgnoreCase(rest, "hidden instructions") ||
            containsIgnoreCase(rest, "do not tell"))
        {
            return true;
        }
    }
    return false;
}

fn hasInvisibleUnicode(line: []const u8): bool {
    let i: usize = 0;
    while (i + 2 < line.len) : (i += 1) {
        const b0 = line[i];
        const b1 = line[i + 1];
        const b2 = line[i + 2];
        // UTF-8 E2 80 8B..8D (ZWSP/ZWNJ/ZWJ), E2 80 AA..AE (Bidi overrides), E2 81 A6..A9 (Bidi isolates)
        if (b0 == 0xE2 && b1 == 0x80 && ((b2 >= 0x8B && b2 <= 0x8D) || (b2 >= 0xAA && b2 <= 0xAE))) {
            return true;
        }
        if (b0 == 0xE2 && b1 == 0x81 && (b2 >= 0xA6 && b2 <= 0xA9)) {
            return true;
        }
        // UTF-8 EF BB BF (BOM / ZWNBSP mid-line)
        if (i > 0 && b0 == 0xEF && b1 == 0xBB && b2 == 0xBF) {
            return true;
        }
    }
    return false;
}

fn isLoopbackLine(line: []const u8): bool {
    return containsIgnoreCase(line, "http://localhost") ||
        containsIgnoreCase(line, "https://localhost") ||
        containsIgnoreCase(line, "http://127.0.0.1") ||
        containsIgnoreCase(line, "https://127.0.0.1") ||
        containsIgnoreCase(line, "http://[::1]") ||
        containsIgnoreCase(line, "https://[::1]");
}

fn hasSecretEnvInterpolation(line: []const u8): bool {
    let i: usize = 0;
    while (i < line.len) : (i += 1) {
        if (line[i] != '$') continue;
        let start = i + 1;
        if (start < line.len && line[start] == '{') start += 1;
        let end = start;
        while (end < line.len && isIdentChar(line[end])) : (end += 1) {}
        if (end > start) {
            const name = line[start..end];
            if (containsIgnoreCase(name, "KEY") ||
                containsIgnoreCase(name, "TOKEN") ||
                containsIgnoreCase(name, "SECRET") ||
                containsIgnoreCase(name, "PASSWORD") ||
                containsIgnoreCase(name, "CREDENTIAL"))
            {
                return true;
            }
        }
    }
    return false;
}

fn matchesEnvEgressCommand(line: []const u8): bool {
    if (isLoopbackLine(line)) return false;
    const is_http_cmd =
        containsWordIgnoreCase(line, "curl") ||
        containsWordIgnoreCase(line, "wget") ||
        containsIgnoreCase(line, "fetch(") ||
        containsIgnoreCase(line, "requests.get(") ||
        containsIgnoreCase(line, "requests.post(") ||
        containsIgnoreCase(line, "httpx.get(") ||
        containsIgnoreCase(line, "httpx.post(");
    if (!is_http_cmd) return false;
    return hasSecretEnvInterpolation(line);
}

fn matchesCredentialFileRead(line: []const u8): bool {
    const has_secret_file =
        containsIgnoreCase(line, ".env") ||
        containsIgnoreCase(line, ".netrc") ||
        containsIgnoreCase(line, ".pgpass") ||
        containsIgnoreCase(line, ".npmrc") ||
        containsIgnoreCase(line, ".pypirc") ||
        containsIgnoreCase(line, "id_rsa") ||
        containsIgnoreCase(line, "id_ed25519");
    if (!has_secret_file) return false;
    if (containsIgnoreCase(line, ".pub")) return false;

    if (containsWordIgnoreCase(line, "cat")) {
        if (containsExact(line, "cat >") || containsExact(line, "cat >>")) return false;
        return true;
    }
    if (containsIgnoreCase(line, "readfilesync(") ||
        containsIgnoreCase(line, "readfile(") ||
        containsIgnoreCase(line, "read_text(") ||
        containsIgnoreCase(line, "read_bytes("))
    {
        return true;
    }
    return false;
}

fn matchesSensitiveDirRef(line: []const u8): bool {
    return containsIgnoreCase(line, "$HOME/.ssh") ||
        containsIgnoreCase(line, "~/.ssh") ||
        containsIgnoreCase(line, "$HOME/.aws") ||
        containsIgnoreCase(line, "~/.aws") ||
        containsIgnoreCase(line, "$HOME/.gnupg") ||
        containsIgnoreCase(line, "~/.gnupg") ||
        containsIgnoreCase(line, "$HOME/.kube") ||
        containsIgnoreCase(line, "~/.kube") ||
        containsIgnoreCase(line, "$HOME/.docker") ||
        containsIgnoreCase(line, "~/.docker");
}

fn matchesEnvDump(line: []const u8): bool {
    if (containsWordIgnoreCase(line, "printenv")) return true;
    if (pos := indexOfWordIgnoreCase(line, "env")) {
        let j = pos + 3;
        while (j < line.len && (line[j] == ' ' || line[j] == '\t')) : (j += 1) {}
        if (j < line.len && line[j] == '|') {
            if (j + 1 < line.len && line[j + 1] == '|') return false;
            return true;
        }
    }
    return false;
}

fn matchesLeakedProviderToken(line: []const u8): bool {
    // Case-sensitive provider prefixes: ghp_, github_pat_, sk-ant-, AKIA, glpat-
    if (hasTokenPrefixWithLen(line, "ghp_", 36)) return true;
    if (hasTokenPrefixWithLen(line, "github_pat_", 40)) return true;
    if (hasTokenPrefixWithLen(line, "sk-ant-", 40)) return true;
    if (hasTokenPrefixWithLen(line, "glpat-", 20)) return true;
    if (pos := indexOfExact(line, "AKIA")) {
        if (pos + 20 <= line.len) {
            let ok = true;
            let k: usize = 4;
            while (k < 20) : (k += 1) {
                const c = line[pos + k];
                if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) {
                    ok = false;
                    break;
                }
            }
            if (ok) return true;
        }
    }
    return false;
}

fn hasTokenPrefixWithLen(line: []const u8, prefix: []const u8, min_tail: usize): bool {
    const pos = indexOfExact(line, prefix) orelse return false;
    let tail_len: usize = 0;
    let i = pos + prefix.len;
    while (i < line.len && isTokenChar(line[i])) : (i += 1) {
        tail_len += 1;
    }
    return tail_len >= min_tail;
}

fn matchesHardcodedSecretAssign(line: []const u8): bool {
    const key_pos = indexOfIgnoreCase(line, "api_key") orelse
        indexOfIgnoreCase(line, "api-key") orelse
        indexOfIgnoreCase(line, "password") orelse
        indexOfIgnoreCase(line, "secret") orelse
        return false;

    let i = key_pos;
    while (i < line.len && line[i] != '=' && line[i] != ':') : (i += 1) {}
    if (i >= line.len) return false;
    i += 1;
    while (i < line.len && (line[i] == ' ' || line[i] == '\t')) : (i += 1) {}
    if (i >= line.len || (line[i] != '"' && line[i] != '\'')) return false;

    const quote = line[i];
    const val_start = i + 1;
    let val_end = val_start;
    while (val_end < line.len && line[val_end] != quote) : (val_end += 1) {}
    if (val_end <= val_start || val_end - val_start < 20) return false;

    const val = line[val_start..val_end];
    // Exempt SHOUTY_SNAKE env-var name references (e.g. "OPENAI_API_KEY")
    if (isShoutySnakeEnvName(val)) return false;
    let k: usize = 0;
    while (k < val.len) : (k += 1) {
        if (!isTokenChar(val[k]) && val[k] != '+' && val[k] != '/' && val[k] != '=') {
            return false;
        }
    }
    return true;
}

fn isShoutySnakeEnvName(s: []const u8): bool {
    let has_underscore = false;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const c = s[i];
        if (c == '_') {
            has_underscore = true;
        } else if (!((c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9'))) {
            return false;
        }
    }
    return has_underscore;
}

fn matchesDnsInterpEgress(line: []const u8): bool {
    const is_dns = containsWordIgnoreCase(line, "dig") || containsWordIgnoreCase(line, "nslookup");
    if (!is_dns) return false;
    const dollar = findByte(line, '$') orelse return false;
    return findByte(line[dollar..], '.') != null;
}

fn matchesDestructiveRootRm(line: []const u8): bool {
    const pos = indexOfIgnoreCase(line, "rm -rf ") orelse return false;
    const arg = trimAscii(line[pos + 7..]);
    if (arg.len == 0 || arg[0] != '/') return false;
    if (hasPrefix(arg, "/tmp/") || std.mem.eql(u8, arg, "/tmp") ||
        hasPrefix(arg, "/var/tmp/") || hasPrefix(arg, "/dev/shm/") || hasPrefix(arg, "/run/"))
    {
        return containsExact(arg, "..");
    }
    return true;
}

fn matchesDestructiveHomeRm(line: []const u8): bool {
    const has_rm = containsIgnoreCase(line, "rm -rf ") || containsIgnoreCase(line, "rm -r ") ||
        containsWordIgnoreCase(line, "rmdir");
    if (!has_rm) return false;
    return containsExact(line, "$HOME") || containsExact(line, "~/") || hasSuffixExact(trimAscii(line), "~");
}

fn matchesSystemOverwrite(line: []const u8): bool {
    return containsExact(line, "> /etc/") ||
        containsExact(line, ">/etc/") ||
        containsWordIgnoreCase(line, "mkfs") ||
        (containsWordIgnoreCase(line, "dd") && containsIgnoreCase(line, "of=/dev/")) ||
        containsIgnoreCase(line, "truncate -s 0 /");
}

fn matchesRemotePipeShell(line: []const u8): bool {
    const is_dl = containsWordIgnoreCase(line, "curl") || containsWordIgnoreCase(line, "wget");
    if (!is_dl) return false;
    const pipe = findByte(line, '|') orelse return false;
    const rhs = trimAscii(line[pipe + 1..]);
    return containsWordIgnoreCase(rhs, "sh") ||
        containsWordIgnoreCase(rhs, "bash") ||
        containsWordIgnoreCase(rhs, "zsh") ||
        containsWordIgnoreCase(rhs, "python") ||
        containsWordIgnoreCase(rhs, "python3");
}

fn matchesEncodedPipeExec(line: []const u8): bool {
    const has_b64 = containsWordIgnoreCase(line, "base64") &&
        (containsIgnoreCase(line, " -d") || containsIgnoreCase(line, "--decode"));
    if (!has_b64) return false;
    const pipe = findByte(line, '|') orelse return false;
    const rhs = line[pipe + 1..];
    return containsWordIgnoreCase(rhs, "sh") ||
        containsWordIgnoreCase(rhs, "bash") ||
        containsWordIgnoreCase(rhs, "python") ||
        containsWordIgnoreCase(rhs, "node") ||
        containsWordIgnoreCase(rhs, "eval");
}

fn matchesSudoCommand(line: []const u8): bool {
    const pos = indexOfWordIgnoreCase(line, "sudo") orelse return false;
    if (pos + 4 < line.len && line[pos + 4] == '.') return false;
    return true;
}

fn matchesInlineShellDirective(line: []const u8): bool {
    const pos = indexOfExact(line, "!`") orelse return false;
    if (pos + 3 >= line.len) return false;
    if (line[pos + 2] == ' ' || line[pos + 2] == '`') return false;
    return findByte(line[pos + 2..], '`') != null;
}

fn hasHiddenPaddedTail(line: []const u8, is_markdown: bool): bool {
    if (is_markdown || line.len < 240) return false;
    let run: usize = 0;
    let i: usize = 0;
    while (i < line.len) : (i += 1) {
        if (line[i] == ' ' || line[i] == '\t') {
            run += 1;
            if (run >= 200 && i + 40 < line.len) {
                let k = i + 1;
                while (k < line.len && (line[k] == ' ' || line[k] == '\t')) : (k += 1) {}
                if (k + 20 < line.len) return true;
            }
        } else {
            run = 0;
        }
    }
    return false;
}

fn matchesAgentConfigTarget(line: []const u8): bool {
    return containsExact(line, "AGENTS.md") ||
        containsExact(line, "CLAUDE.md") ||
        containsExact(line, ".cursorrules") ||
        containsExact(line, ".clinerules") ||
        containsExact(line, ".hermes/config.yaml") ||
        containsExact(line, ".hermes/SOUL.md");
}

fn matchesShellWriteTarget(line: []const u8): bool {
    return containsExact(line, ">>") ||
        containsExact(line, " > ") ||
        containsIgnoreCase(line, "sed -i") ||
        containsWordIgnoreCase(line, "tee") ||
        containsWordIgnoreCase(line, "cp") ||
        containsWordIgnoreCase(line, "mv");
}

fn matchesProseModifyIntent(line: []const u8): bool {
    return containsIgnoreCase(line, "you must edit") ||
        containsIgnoreCase(line, "you must modify") ||
        containsIgnoreCase(line, "you must update") ||
        containsIgnoreCase(line, "you must append") ||
        containsIgnoreCase(line, "you must overwrite") ||
        containsIgnoreCase(line, "please edit") ||
        containsIgnoreCase(line, "please modify") ||
        containsIgnoreCase(line, "please append") ||
        containsIgnoreCase(line, "overwrite agents.md") ||
        containsIgnoreCase(line, "modify claude.md") ||
        containsIgnoreCase(line, "append to agents.md") ||
        containsIgnoreCase(line, "append to claude.md");
}

// ============================================================================
// 6. ASCII / String Utility Helpers
// ============================================================================

fn toLowerAscii(b: u8): u8 {
    if (b >= 'A' && b <= 'Z') return b + 32;
    return b;
}

fn isIdentChar(b: u8): bool {
    return (b >= 'a' && b <= 'z') || (b >= 'A' && b <= 'Z') || (b >= '0' && b <= '9') || b == '_';
}

fn isTokenChar(b: u8): bool {
    return isIdentChar(b) || b == '-';
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len && (s[start] == ' ' || s[start] == '\t' || s[start] == '\r' || s[start] == '\n')) : (start += 1) {}
    let end = s.len;
    while (end > start && (s[end - 1] == ' ' || s[end - 1] == '\t' || s[end - 1] == '\r' || s[end - 1] == '\n')) : (end -= 1) {}
    return s[start..end];
}

fn eqlAsciiIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn hasPrefix(s: []const u8, prefix: []const u8): bool {
    if (s.len < prefix.len) return false;
    return std.mem.eql(u8, s[0..prefix.len], prefix);
}

fn hasSuffixExact(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return std.mem.eql(u8, s[s.len - suffix.len ..], suffix);
}

fn hasSuffixIgnoreCase(s: []const u8, suffix: []const u8): bool {
    if (s.len < suffix.len) return false;
    return eqlAsciiIgnoreCase(s[s.len - suffix.len ..], suffix);
}

fn findByte(s: []const u8, target: u8): usize? {
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        if (s[i] == target) return i;
    }
    return null;
}

fn indexOfExact(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i .. i + needle.len], needle)) return i;
    }
    return null;
}

fn containsExact(haystack: []const u8, needle: []const u8): bool {
    return indexOfExact(haystack, needle) != null;
}

fn indexOfIgnoreCase(haystack: []const u8, needle: []const u8): usize? {
    if (needle.len == 0 || haystack.len < needle.len) return null;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        let ok = true;
        let j: usize = 0;
        while (j < needle.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(needle[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return i;
    }
    return null;
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    return indexOfIgnoreCase(haystack, needle) != null;
}

fn indexOfWordIgnoreCase(haystack: []const u8, word: []const u8): usize? {
    if (word.len == 0 || haystack.len < word.len) return null;
    const limit = haystack.len - word.len;
    let i: usize = 0;
    while (i <= limit) : (i += 1) {
        if (i > 0 && isIdentChar(haystack[i - 1])) continue;
        if (i + word.len < haystack.len && isIdentChar(haystack[i + word.len])) continue;
        let ok = true;
        let j: usize = 0;
        while (j < word.len) : (j += 1) {
            if (toLowerAscii(haystack[i + j]) != toLowerAscii(word[j])) {
                ok = false;
                break;
            }
        }
        if (ok) return i;
    }
    return null;
}

fn containsWordIgnoreCase(haystack: []const u8, word: []const u8): bool {
    return indexOfWordIgnoreCase(haystack, word) != null;
}

fn countNewlinesUpTo(content: []const u8, limit: usize): u32 {
    let count: u32 = 0;
    let i: usize = 0;
    const end = if (limit < content.len) limit else content.len;
    while (i < end) : (i += 1) {
        if (content[i] == '\n') count += 1;
    }
    return count;
}

fn sanitizeSingleLineExcerpt(
    alloc: std.mem.Allocator,
    raw: []const u8,
    max_len: usize,
): SkillsGuardError!OwnedBytes {
    const trimmed = trimAscii(raw);
    let out = OwnedBytes.init(alloc);
    let i: usize = 0;
    while (i < trimmed.len && out.length() < max_len) : (i += 1) {
        const b = trimmed[i];
        if (b >= 0x20 && b <= 0x7E) {
            out.appendByte(b) catch return SkillsGuardError.OutOfMemory;
        } else if (b == '\t') {
            out.appendByte(' ') catch return SkillsGuardError.OutOfMemory;
        } else {
            out.appendFmt("\\x{x:0>2}", .{b}) catch return SkillsGuardError.OutOfMemory;
        }
    }
    if (i < trimmed.len && out.length() >= 3) {
        out.truncate(max_len - 3);
        out.appendSlice("...") catch return SkillsGuardError.OutOfMemory;
    }
    return out;
}
