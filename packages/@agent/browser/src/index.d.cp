// Type definitions for CP

import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";
export error BrowserKitError { OutOfMemory, InvalidConfig, EmptyTenantId, EmptySessionId, EmptyTabId, EmptyUrl, InvalidUrl, UnsupportedScheme, SsrfBlocked, DomainNotAllowed, DomainDenied, SensitiveFieldBlocked, ActionBudgetExceeded, ActionLoopDetected, ElementRefNotFound, TenantNotFound, TenantCapacityExceeded, SessionNotFound, SessionAlreadyExists, SessionCapacityExceeded, TabNotFound, TabAlreadyExists, TabCapacityExceeded, CannotCloseLastTab, HistoryBoundaryReached, RuleCapacityExceeded, EmptyPattern, InvalidPattern, ArchiveTooSmall, ArchiveTooLarge, InvalidArchiveMagic, UnsupportedArchiveVersion, ChecksumMismatch, CorruptedArchive, CompressionFailed, DecompressionFailed }

export enum NodeRole {
    Document = 0,
    Generic = 1,
    Button = 2,
    Link = 3,
    Input = 4,
    Textarea = 5,
    Select = 6,
    Checkbox = 7,
    Radio = 8,
    Heading = 9,
    Paragraph = 10,
    ListItem = 11,
    Image = 12,
    Navigation = 13,
    Form = 14,
    Dialog = 15,
    MenuItem = 16,
    Tab = 17,
    Table = 18,
    Cell = 19,
    Banner = 20,
    Footer = 21,
    Main = 22,
    Region = 23
}

export enum InputKind {
    None = 0,
    Text = 1,
    Email = 2,
    Password = 3,
    Search = 4,
    Number = 5,
    Tel = 6,
    Url = 7,
    Date = 8,
    File = 9,
    Hidden = 10,
    CreditCard = 11,
    Cvv = 12,
    Ssn = 13,
    Otp = 14
}

export enum ActionKind {
    Navigate = 0,
    Click = 1,
    TypeText = 2,
    Clear = 3,
    SelectOption = 4,
    Submit = 5,
    Scroll = 6,
    Wait = 7,
    Back = 8,
    Forward = 9,
    OpenTab = 10,
    SwitchTab = 11,
    CloseTab = 12,
    Extract = 13,
    Screenshot = 14
}

export enum PolicyDecisionKind {
    Allow = 0,
    DenyScheme = 1,
    DenySsrf = 2,
    DenyDomainBlocklist = 3,
    DenyDomainNotAllowlisted = 4,
    DenySensitiveField = 5,
    DenyBudgetExceeded = 6,
    DenyActionLoop = 7,
    DenyInvalidTarget = 8
}

export enum DomainRuleKind {
    Allow = 0,
    Deny = 1
}

export class BrowserKitConfig {
    zstd_level: i32,
    max_tenants: usize,
    max_sessions_per_tenant: usize,
    max_tabs_per_session: usize,
    max_history_per_tab: usize,
    max_trace_entries: usize,
    max_rules_per_tenant: usize,
    max_archive_bytes: usize,
    default_max_steps_per_session: u32,
    default_loop_repeat_threshold: u32,
    fn validate(): !void;
}

export class DomNodeInput {
    node_id: u32,
    parent_id: u32,
    depth: u16,
    role: NodeRole,
    input_kind: InputKind,
    tag: &[]u8,
    dom_id: &[]u8,
    name_attr: &[]u8,
    aria_label: &[]u8,
    placeholder: &[]u8,
    href: &[]u8,
    text: &[]u8,
    value: &[]u8,
    css_selector: &[]u8,
    hidden: bool,
    aria_hidden: bool,
    display_none: bool,
    visibility_hidden: bool,
    opacity_zero: bool,
    disabled: bool,
    readonly: bool,
    checked: bool,
    required: bool,
}

export class CompactOptions {
    max_nodes: usize,
    max_text_len: usize,
    include_headings: bool,
    include_landmarks: bool,
    include_urls: bool,
    strip_hidden_nodes: bool,
    strip_prompt_directives: bool,
    preserve_disabled: bool,
}

export class ElementRefEntry {
    alloc: std.mem.Allocator,
    ref_id: u32,
    node_id: u32,
    role: NodeRole,
    input_kind: InputKind,
    sensitive: bool,
    disabled: bool,
    tag: []u8,
    label: []u8,
    placeholder: []u8,
    href: []u8,
    css_selector: []u8,
    name_attr: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ElementRefEntry);
    fn clone(out_alloc: std.mem.Allocator): !ElementRefEntry;
}

export class CompactStats {
    input_node_count: u32,
    kept_node_count: u32,
    interactive_ref_count: u32,
    dropped_decorative_count: u32,
    stripped_hidden_count: u32,
    stripped_injection_count: u32,
    sensitive_field_count: u32,
    raw_text_bytes: u64,
    compact_bytes: u64,
    estimated_raw_tokens: u64,
    estimated_compact_tokens: u64,
    reduction_bps: u32,
}

export class CompactTreeResult {
    alloc: std.mem.Allocator,
    prompt_text: []u8,
    refs: []ElementRefEntry,
    stats: CompactStats,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut CompactTreeResult);
    fn findRefIndex(ref_id: u32): usize?;
}

export class ParsedUrl {
    scheme: &[]u8,
    host: &[]u8,
    port: u16,
    path: &[]u8,
    is_ipv4: bool,
    is_ipv6: bool,
    ipv4_octets: [4]u8,
    ipv6_bytes: [16]u8,
}

export class TenantPolicyConfig {
    allow_http: bool,
    allow_https: bool,
    allow_private_network: bool,
    allow_sensitive_fill: bool,
    require_allowlist: bool,
    max_steps_per_session: u32,
    loop_repeat_threshold: u32,
    strip_prompt_injections: bool,
}

export class ActionRequest {
    tenant_id: &[]u8,
    session_id: &[]u8,
    tab_id: &[]u8,
    kind: ActionKind,
    url: &[]u8,
    ref_id: u32,
    text_value: &[]u8,
    selector: &[]u8,
    authorized_sensitive: bool,
    now_ms: i64,
}

export class PolicyVerdict {
    alloc: std.mem.Allocator,
    allowed: bool,
    decision: PolicyDecisionKind,
    reason: []u8,
    matched_rule: []u8,
    sensitive_detected: bool,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PolicyVerdict);
}

export class PlanValidationResult {
    alloc: std.mem.Allocator,
    all_allowed: bool,
    total_actions: u32,
    allowed_count: u32,
    denied_count: u32,
    first_denied_index: u32,
    first_decision: PolicyDecisionKind,
    first_reason: []u8,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut PlanValidationResult);
}

export class ActionTraceEntry {
    alloc: std.mem.Allocator,
    seq: u64,
    timestamp_ms: i64,
    tab_id: []u8,
    kind: ActionKind,
    ref_id: u32,
    target_summary: []u8,
    allowed: bool,
    decision: PolicyDecisionKind,
    fingerprint: u64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut ActionTraceEntry);
    fn clone(out_alloc: std.mem.Allocator): !ActionTraceEntry;
}

export class SessionSnapshot {
    alloc: std.mem.Allocator,
    tenant_id: []u8,
    session_id: []u8,
    active_tab_id: []u8,
    active_url: []u8,
    active_title: []u8,
    tab_count: u32,
    history_len: u32,
    history_index: u32,
    step_count: u32,
    max_steps: u32,
    consecutive_repeats: u32,
    trace_count: u32,
    active_ref_count: u32,
    created_at_ms: i64,
    updated_at_ms: i64,
    freed: bool,
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut SessionSnapshot);
}

export class HubMetrics {
    tenant_count: usize,
    session_count: usize,
    tab_count: usize,
    total_actions_evaluated: u64,
    total_actions_allowed: u64,
    total_actions_denied: u64,
    total_ssrf_blocked: u64,
    total_sensitive_blocked: u64,
    total_loops_detected: u64,
    total_snapshots_compacted: u64,
    total_injections_stripped: u64,
}

export class ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    session_count: u32,
    fn compressionRatioBps(): u32;
}

export class ArchiveImportReport {
    tenants_imported: u32,
    sessions_imported: u32,
    tabs_imported: u32,
    rules_imported: u32,
    traces_imported: u32,
    refs_imported: u32,
    raw_bytes: u64,
    compressed_bytes: u64,
}

export fn computeFnv1a64(data: &[]u8): u64;
export fn fnv1aUpdate(hash_in: u64, data: &[]u8): u64;
export fn fnv1aUpdateU64(hash_in: u64, val: u64): u64;
export fn computeActionFingerprint(kind: ActionKind, ref_id: u32, url: &[]u8, text_value: &[]u8, selector: &[]u8): u64;
export fn dupSlice(alloc: std.mem.Allocator, src: &[]u8): ![]u8;
export fn asciiLower(c: u8): u8;
export fn eqlIgnoreCase(a: &[]u8, b: &[]u8): bool;
export fn startsWithIgnoreCase(haystack: &[]u8, prefix: &[]u8): bool;
export fn endsWithIgnoreCase(haystack: &[]u8, suffix: &[]u8): bool;
export fn containsIgnoreCase(haystack: &[]u8, needle: &[]u8): bool;
export fn trimAscii(s: &[]u8): &[]u8;
export fn writeU16LeAt(buf: []u8, offset: usize, v: u16);
export fn writeU32LeAt(buf: []u8, offset: usize, v: u32);
export fn writeU64LeAt(buf: []u8, offset: usize, v: u64);
export fn readU16LeAt(buf: &[]u8, offset: usize): u16;
export fn readU32LeAt(buf: &[]u8, offset: usize): u32;
export fn readU64LeAt(buf: &[]u8, offset: usize): u64;
export fn appendU8(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): !void;
export fn appendU16Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u16): !void;
export fn appendU32Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): !void;
export fn appendU64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): !void;
export fn appendI64Le(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): !void;
export fn appendLenPrefixed(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export class BinaryCursor {
    data: &[]u8,
    pos: usize,
    fn readU8(_: auto): !u8;
    fn readU16Le(_: auto): !u16;
    fn readU32Le(_: auto): !u32;
    fn readU64Le(_: auto): !u64;
    fn readI64Le(_: auto): !i64;
    fn readBytes(_: auto): !&[]u8;
}

export fn parseIpv4Octets(host: &[]u8): [4]u8?;
export fn hexVal(c: u8): u8?;
export fn parseIpv6Bytes(raw_host: &[]u8): [16]u8?;
export fn isPrivateOrMetadataIpv4(octets: [4]u8): bool;
export fn isPrivateOrMetadataIpv6(bytes: [16]u8): bool;
export fn isBlockedLocalHost(host: &[]u8): bool;
export fn parseUrl(raw_url: &[]u8): !ParsedUrl;
export fn parsePort(s: &[]u8): !u16;
export fn matchDomainPattern(pattern: &[]u8, host: &[]u8): bool;
export fn isSensitiveField(input_kind: InputKind, name_attr: &[]u8, dom_id: &[]u8, label: &[]u8, placeholder: &[]u8): bool;
export fn containsPromptDirective(text: &[]u8): bool;
export fn nodeIsHidden(n: DomNodeInput): bool;
export fn estimateNodeRawBytes(n: DomNodeInput): u64;
export fn appendSanitizedClipped(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: &[]u8, max_len: usize): !void;
export fn appendU32Decimal(buf: &mut std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): !void;
export fn compactAccessibilityTree(alloc: std.mem.Allocator, nodes: &[]DomNodeInput, opts: CompactOptions): !CompactTreeResult;
export fn inspectArchiveHeader(archive: &[]u8): !ArchiveHeader;
export class DomainRuleRecord {
    kind: DomainRuleKind,
    pattern: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PolicyTenantRecord {
    tenant_id: []u8,
    policy: TenantPolicyConfig,
    rules: std.ArrayListUnmanaged(DomainRuleRecord),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn makeVerdict(out_alloc: std.mem.Allocator, allowed: bool, decision: PolicyDecisionKind, reason: &[]u8, matched_rule: &[]u8, sensitive_detected: bool): !PolicyVerdict;
export fn evaluateUrlAgainstRules(out_alloc: std.mem.Allocator, raw_url: &[]u8, policy: TenantPolicyConfig, rules: &[]DomainRuleRecord): !PolicyVerdict;
export class BrowserPolicyEngine {
    alloc: std.mem.Allocator,
    config: BrowserKitConfig,
    tenants: std.ArrayListUnmanaged(PolicyTenantRecord),
    freed: bool,
    fn init(alloc: std.mem.Allocator): !BrowserPolicyEngine;
    fn initWithConfig(alloc: std.mem.Allocator, config: BrowserKitConfig): !BrowserPolicyEngine;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BrowserPolicyEngine);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !usize;
    fn setTenantPolicy(_: auto, tenant_id: &[]u8, policy: TenantPolicyConfig): !void;
    fn getTenantPolicy(tenant_id: &[]u8): TenantPolicyConfig;
    fn addDomainRule(_: auto, tenant_id: &[]u8, kind: DomainRuleKind, pattern: &[]u8): !void;
    fn clearDomainRules(_: auto, tenant_id: &[]u8): !void;
    fn validateNavigationUrl(out_alloc: std.mem.Allocator, tenant_id: &[]u8, raw_url: &[]u8): !PolicyVerdict;
    fn validateAction(out_alloc: std.mem.Allocator, req: ActionRequest, target_ref: ElementRefEntry?, current_steps: u32, consecutive_repeats: u32): !PolicyVerdict;
    fn validateActionPlan(out_alloc: std.mem.Allocator, tenant_id: &[]u8, actions: &[]ActionRequest, refs: &[]ElementRefEntry, starting_steps: u32): !PlanValidationResult;
}

export class TabRecord {
    tab_id: []u8,
    title: []u8,
    history: std.ArrayListUnmanaged([]u8),
    history_index: usize,
    refs: std.ArrayListUnmanaged(ElementRefEntry),
    last_compact_prompt: []u8,
    last_stats: CompactStats,
    created_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn currentUrl(): &[]u8;
    fn clearRefs(_: auto);
    fn findRefIndex(ref_id: u32): usize?;
    fn pushUrl(_: auto, alloc: std.mem.Allocator, url: &[]u8, max_history: usize): !void;
}

export class SessionRecord {
    session_id: []u8,
    tabs: std.ArrayListUnmanaged(TabRecord),
    active_tab_index: usize,
    step_count: u32,
    last_action_fingerprint: u64,
    consecutive_repeats: u32,
    next_trace_seq: u64,
    traces: std.ArrayListUnmanaged(ActionTraceEntry),
    created_at_ms: i64,
    updated_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findTabIndex(tab_id: &[]u8): usize?;
    fn appendTrace(_: auto, alloc: std.mem.Allocator, max_traces: usize, tab_id: &[]u8, kind: ActionKind, ref_id: u32, target_summary: &[]u8, allowed: bool, decision: PolicyDecisionKind, fingerprint: u64, now_ms: i64): !void;
}

export class TenantHubRecord {
    tenant_id: []u8,
    policy: TenantPolicyConfig,
    rules: std.ArrayListUnmanaged(DomainRuleRecord),
    sessions: std.ArrayListUnmanaged(SessionRecord),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findSessionIndex(session_id: &[]u8): usize?;
}

export class SerializedPayload {
    raw: []u8,
    session_count: u32,
}

export class BrowserSessionHub {
    alloc: std.mem.Allocator,
    config: BrowserKitConfig,
    tenants: std.ArrayListUnmanaged(TenantHubRecord),
    total_actions_evaluated: u64,
    total_actions_allowed: u64,
    total_actions_denied: u64,
    total_ssrf_blocked: u64,
    total_sensitive_blocked: u64,
    total_loops_detected: u64,
    total_snapshots_compacted: u64,
    total_injections_stripped: u64,
    freed: bool,
    fn init(alloc: std.mem.Allocator): !BrowserSessionHub;
    fn initWithConfig(alloc: std.mem.Allocator, config: BrowserKitConfig): !BrowserSessionHub;
    fn deinit(_: auto);
    fn __cp_deinit(_: &mut BrowserSessionHub);
    fn findTenantIndex(tenant_id: &[]u8): usize?;
    fn ensureTenant(_: auto, tenant_id: &[]u8): !usize;
    fn setTenantPolicy(_: auto, tenant_id: &[]u8, policy: TenantPolicyConfig): !void;
    fn getTenantPolicy(tenant_id: &[]u8): TenantPolicyConfig;
    fn addDomainRule(_: auto, tenant_id: &[]u8, kind: DomainRuleKind, pattern: &[]u8): !void;
    fn clearDomainRules(_: auto, tenant_id: &[]u8): !void;
    fn validateNavigationUrl(out_alloc: std.mem.Allocator, tenant_id: &[]u8, raw_url: &[]u8): !PolicyVerdict;
    fn enforceUrlPolicy(_: auto, tenant_idx: usize, raw_url: &[]u8): !void;
    fn createSession(_: auto, tenant_id: &[]u8, session_id: &[]u8, initial_url: &[]u8, now_ms: i64): !void;
    fn closeSession(_: auto, tenant_id: &[]u8, session_id: &[]u8): !void;
    fn hasSession(tenant_id: &[]u8, session_id: &[]u8): bool;
    fn tenantCount(): usize;
    fn sessionCount(): usize;
    fn openTab(_: auto, tenant_id: &[]u8, session_id: &[]u8, tab_id: &[]u8, initial_url: &[]u8, now_ms: i64): !void;
    fn switchTab(_: auto, tenant_id: &[]u8, session_id: &[]u8, tab_id: &[]u8, now_ms: i64): !void;
    fn closeTab(_: auto, tenant_id: &[]u8, session_id: &[]u8, tab_id: &[]u8, now_ms: i64): !void;
    fn navigate(_: auto, tenant_id: &[]u8, session_id: &[]u8, url: &[]u8, title: &[]u8, now_ms: i64): !void;
    fn goBack(_: auto, tenant_id: &[]u8, session_id: &[]u8, now_ms: i64): !&[]u8;
    fn goForward(_: auto, tenant_id: &[]u8, session_id: &[]u8, now_ms: i64): !&[]u8;
    fn currentUrl(tenant_id: &[]u8, session_id: &[]u8): !&[]u8;
    fn ingestDomSnapshot(_: auto, out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, nodes: &[]DomNodeInput, opts: CompactOptions, now_ms: i64): !CompactTreeResult;
    fn resolveElementRef(out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, ref_id: u32): !ElementRefEntry;
    fn executeAction(_: auto, out_alloc: std.mem.Allocator, req: ActionRequest): !PolicyVerdict;
    fn validateActionPlan(out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8, actions: &[]ActionRequest): !PlanValidationResult;
    fn getSessionSnapshot(out_alloc: std.mem.Allocator, tenant_id: &[]u8, session_id: &[]u8): !SessionSnapshot;
    fn getMetrics(): HubMetrics;
    fn renderMarkdownReport(out_alloc: std.mem.Allocator): ![]u8;
    fn serializeHubPayload(out_alloc: std.mem.Allocator, tenant_filter: &[]u8): !SerializedPayload;
    fn buildArchiveFrame(out_alloc: std.mem.Allocator, tenant_filter: &[]u8): ![]u8;
    fn exportArchive(out_alloc: std.mem.Allocator): ![]u8;
    fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: &[]u8): ![]u8;
    fn importArchive(_: auto, archive: &[]u8): !ArchiveImportReport;
}

