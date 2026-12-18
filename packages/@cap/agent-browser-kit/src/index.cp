// @cap/agent-browser-kit — Pure-CP, zero-FFI multi-tenant AI Agent Browser-Use kit
// for CapSurf headless browser & Capdux/CapClaw platforms.
//
// Architecture:
//   1. DOM / Accessibility Tree Extreme Compression & Interactive Element Indexing:
//      - `compactAccessibilityTree` filters decorative/non-interactive DOM nodes and
//        compacts interactive & semantic nodes into dense LLM prompt lines such as
//        `[1] <button> "Sign In"` and `[2] <input type="email" placeholder="Work email">`.
//      - Propagates visibility state down the node tree to strip `hidden`, `aria-hidden`,
//        `display:none`, `visibility:hidden`, and `opacity:0` subtrees, removing hidden
//        indirect prompt directives while reporting exact byte/token reduction ratios
//        (typically 80–95%).
//   2. Zero-Trust Browser Action Policy Engine (`BrowserPolicyEngine` / `validateAction`):
//      - URL navigation SSRF & scheme guard: blocks `file://`, `javascript:`, `data:`,
//        `vbscript:`, `blob:`, `ftp:`, loopback/private/link-local/cloud-metadata IPs
//        (`127.0.0.0/8`, `localhost`, `169.254.169.254`, `10.0.0.0/8`, `172.16.0.0/12`,
//        `192.168.0.0/16`, `[::1]`, `[fe80::]/10`, `[fc00::]/7`,
//        `[::ffff:169.254.169.254]`, `[::ffff:127.0.0.1]`), plus per-tenant wildcard
//        domain allowlists and denylists (`*.example.com`).
//      - Sensitive form protection: detects `password`, `cvv`, `ssn`, `credit-card`,
//        `otp`, and secret inputs by InputKind or attribute heuristics and blocks
//        unauthorized auto-fill or exfiltration.
//      - Action budget & anti-infinite-loop guard: enforces per-session step caps
//        (`ActionBudgetExceeded`) and consecutive identical action detection
//        (`ActionLoopDetected`), plus structured action-plan batch validation.
//   3. Multi-Tenant Browser Session, Multi-Tab & Navigation History State Machine:
//      - `BrowserSessionHub` isolates sessions per tenant, manages multi-tab open /
//        switch / close lifecycles, maintains per-tab forward/backward URL history,
//        binds compacted DOM snapshot element refs for `resolveElementRef(ref_id)`
//        reverse lookup, and records full action execution traces.
//   4. RFC 8878 Zstd ("BRK1") Cold Archive & Lossless Restore:
//      - 36-byte dual FNV-1a64 self-verifying `"BRK1"` frame compressed via `cap:pack`
//        `zstdCompressWithLevel`/`zstdDecompress`, supporting full and per-tenant
//        export, single-bit tamper detection (`ChecksumMismatch`), and atomic
//        cross-instance cold recovery for hibernated Browser-Use Agents.
//
// Zero external C/FFI deps, explicit `std.mem.Allocator`, deterministic `~init()`/`deinit()` RAII.

const std = @import("std");
import { zstdCompressWithLevel, zstdDecompress } from "cap:pack";

pub const BRK_MAGIC: []const u8 = "BRK1";
pub const BRK_VERSION: u8 = 1;
pub const BRK_HEADER_SIZE: usize = 36;
pub const BRK_FLAG_ZSTD: u8 = 1;

pub const DEFAULT_ZSTD_LEVEL: i32 = 3;
pub const DEFAULT_MAX_TENANTS: usize = 2_048;
pub const DEFAULT_MAX_SESSIONS_PER_TENANT: usize = 64;
pub const DEFAULT_MAX_TABS_PER_SESSION: usize = 32;
pub const DEFAULT_MAX_HISTORY_PER_TAB: usize = 128;
pub const DEFAULT_MAX_STEPS_PER_SESSION: u32 = 64;
pub const DEFAULT_LOOP_REPEAT_THRESHOLD: u32 = 3;
pub const DEFAULT_MAX_NODES_PER_SNAPSHOT: usize = 4_096;
pub const DEFAULT_MAX_TEXT_PER_NODE: usize = 240;
pub const DEFAULT_MAX_TRACE_ENTRIES: usize = 512;
pub const DEFAULT_MAX_RULES_PER_TENANT: usize = 256;
pub const DEFAULT_MAX_ARCHIVE_BYTES: usize = 64 * 1024 * 1024;

const FNV_OFFSET_BASIS: u64 = 0xcbf29ce484222325;
const FNV_PRIME: u64 = 0x100000001b3;

// ============================================================================
// 1. Errors, Enums & Public Data Structures
// ============================================================================

pub err BrowserKitError {
    OutOfMemory,
    InvalidConfig,
    EmptyTenantId,
    EmptySessionId,
    EmptyTabId,
    EmptyUrl,
    InvalidUrl,
    UnsupportedScheme,
    SsrfBlocked,
    DomainNotAllowed,
    DomainDenied,
    SensitiveFieldBlocked,
    ActionBudgetExceeded,
    ActionLoopDetected,
    ElementRefNotFound,
    TenantNotFound,
    TenantCapacityExceeded,
    SessionNotFound,
    SessionAlreadyExists,
    SessionCapacityExceeded,
    TabNotFound,
    TabAlreadyExists,
    TabCapacityExceeded,
    CannotCloseLastTab,
    HistoryBoundaryReached,
    RuleCapacityExceeded,
    EmptyPattern,
    InvalidPattern,
    ArchiveTooSmall,
    ArchiveTooLarge,
    InvalidArchiveMagic,
    UnsupportedArchiveVersion,
    ChecksumMismatch,
    CorruptedArchive,
    CompressionFailed,
    DecompressionFailed,
}

pub enum NodeRole {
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
    Region = 23,

    pub fn isInteractive(): bool {
        return switch (_) {
            .Button, .Link, .Input, .Textarea, .Select, .Checkbox, .Radio, .MenuItem, .Tab => true,
            else => false,
        };
    }

    pub fn isLandmark(): bool {
        return switch (_) {
            .Navigation, .Form, .Dialog, .Banner, .Footer, .Main, .Region => true,
            else => false,
        };
    }

    pub fn asTag(): []const u8 {
        return switch (_) {
            .Document => "document",
            .Generic => "div",
            .Button => "button",
            .Link => "a",
            .Input => "input",
            .Textarea => "textarea",
            .Select => "select",
            .Checkbox => "checkbox",
            .Radio => "radio",
            .Heading => "h",
            .Paragraph => "p",
            .ListItem => "li",
            .Image => "img",
            .Navigation => "nav",
            .Form => "form",
            .Dialog => "dialog",
            .MenuItem => "menuitem",
            .Tab => "tab",
            .Table => "table",
            .Cell => "td",
            .Banner => "header",
            .Footer => "footer",
            .Main => "main",
            .Region => "section",
        };
    }

    pub static fn fromU8(v: u8): NodeRole! {
        return switch (v) {
            0 => .Document,
            1 => .Generic,
            2 => .Button,
            3 => .Link,
            4 => .Input,
            5 => .Textarea,
            6 => .Select,
            7 => .Checkbox,
            8 => .Radio,
            9 => .Heading,
            10 => .Paragraph,
            11 => .ListItem,
            12 => .Image,
            13 => .Navigation,
            14 => .Form,
            15 => .Dialog,
            16 => .MenuItem,
            17 => .Tab,
            18 => .Table,
            19 => .Cell,
            20 => .Banner,
            21 => .Footer,
            22 => .Main,
            23 => .Region,
            else => BrowserKitError.CorruptedArchive,
        };
    }
}

pub enum InputKind {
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
    Otp = 14,

    pub fn isSensitive(): bool {
        return switch (_) {
            .Password, .CreditCard, .Cvv, .Ssn, .Otp => true,
            else => false,
        };
    }

    pub fn asStr(): []const u8 {
        return switch (_) {
            .None => "",
            .Text => "text",
            .Email => "email",
            .Password => "password",
            .Search => "search",
            .Number => "number",
            .Tel => "tel",
            .Url => "url",
            .Date => "date",
            .File => "file",
            .Hidden => "hidden",
            .CreditCard => "credit-card",
            .Cvv => "cvv",
            .Ssn => "ssn",
            .Otp => "otp",
        };
    }

    pub static fn fromU8(v: u8): InputKind! {
        return switch (v) {
            0 => .None,
            1 => .Text,
            2 => .Email,
            3 => .Password,
            4 => .Search,
            5 => .Number,
            6 => .Tel,
            7 => .Url,
            8 => .Date,
            9 => .File,
            10 => .Hidden,
            11 => .CreditCard,
            12 => .Cvv,
            13 => .Ssn,
            14 => .Otp,
            else => BrowserKitError.CorruptedArchive,
        };
    }
}

pub enum ActionKind {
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
    Screenshot = 14,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Navigate => "navigate",
            .Click => "click",
            .TypeText => "type_text",
            .Clear => "clear",
            .SelectOption => "select_option",
            .Submit => "submit",
            .Scroll => "scroll",
            .Wait => "wait",
            .Back => "back",
            .Forward => "forward",
            .OpenTab => "open_tab",
            .SwitchTab => "switch_tab",
            .CloseTab => "close_tab",
            .Extract => "extract",
            .Screenshot => "screenshot",
        };
    }

    pub static fn fromU8(v: u8): ActionKind! {
        return switch (v) {
            0 => .Navigate,
            1 => .Click,
            2 => .TypeText,
            3 => .Clear,
            4 => .SelectOption,
            5 => .Submit,
            6 => .Scroll,
            7 => .Wait,
            8 => .Back,
            9 => .Forward,
            10 => .OpenTab,
            11 => .SwitchTab,
            12 => .CloseTab,
            13 => .Extract,
            14 => .Screenshot,
            else => BrowserKitError.CorruptedArchive,
        };
    }
}

pub enum PolicyDecisionKind {
    Allow = 0,
    DenyScheme = 1,
    DenySsrf = 2,
    DenyDomainBlocklist = 3,
    DenyDomainNotAllowlisted = 4,
    DenySensitiveField = 5,
    DenyBudgetExceeded = 6,
    DenyActionLoop = 7,
    DenyInvalidTarget = 8,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Allow => "allow",
            .DenyScheme => "deny_scheme",
            .DenySsrf => "deny_ssrf",
            .DenyDomainBlocklist => "deny_domain_blocklist",
            .DenyDomainNotAllowlisted => "deny_domain_not_allowlisted",
            .DenySensitiveField => "deny_sensitive_field",
            .DenyBudgetExceeded => "deny_budget_exceeded",
            .DenyActionLoop => "deny_action_loop",
            .DenyInvalidTarget => "deny_invalid_target",
        };
    }

    pub static fn fromU8(v: u8): PolicyDecisionKind! {
        return switch (v) {
            0 => .Allow,
            1 => .DenyScheme,
            2 => .DenySsrf,
            3 => .DenyDomainBlocklist,
            4 => .DenyDomainNotAllowlisted,
            5 => .DenySensitiveField,
            6 => .DenyBudgetExceeded,
            7 => .DenyActionLoop,
            8 => .DenyInvalidTarget,
            else => BrowserKitError.CorruptedArchive,
        };
    }
}

pub enum DomainRuleKind {
    Allow = 0,
    Deny = 1,

    pub static fn fromU8(v: u8): DomainRuleKind! {
        return switch (v) {
            0 => .Allow,
            1 => .Deny,
            else => BrowserKitError.CorruptedArchive,
        };
    }
}

pub struct BrowserKitConfig {
    zstd_level: i32 = DEFAULT_ZSTD_LEVEL,
    max_tenants: usize = DEFAULT_MAX_TENANTS,
    max_sessions_per_tenant: usize = DEFAULT_MAX_SESSIONS_PER_TENANT,
    max_tabs_per_session: usize = DEFAULT_MAX_TABS_PER_SESSION,
    max_history_per_tab: usize = DEFAULT_MAX_HISTORY_PER_TAB,
    max_trace_entries: usize = DEFAULT_MAX_TRACE_ENTRIES,
    max_rules_per_tenant: usize = DEFAULT_MAX_RULES_PER_TENANT,
    max_archive_bytes: usize = DEFAULT_MAX_ARCHIVE_BYTES,
    default_max_steps_per_session: u32 = DEFAULT_MAX_STEPS_PER_SESSION,
    default_loop_repeat_threshold: u32 = DEFAULT_LOOP_REPEAT_THRESHOLD,

    pub fn validate(): void! {
        if (_.zstd_level < 1 || _.zstd_level > 22) {
            return BrowserKitError.InvalidConfig;
        }
        if (_.max_tenants == 0 || _.max_sessions_per_tenant == 0 || _.max_tabs_per_session == 0) {
            return BrowserKitError.InvalidConfig;
        }
        if (_.max_history_per_tab == 0 || _.max_archive_bytes < BRK_HEADER_SIZE) {
            return BrowserKitError.InvalidConfig;
        }
        if (_.default_max_steps_per_session == 0 || _.default_loop_repeat_threshold < 2) {
            return BrowserKitError.InvalidConfig;
        }
    }
}

pub struct DomNodeInput {
    node_id: u32,
    parent_id: u32 = 0,
    depth: u16 = 0,
    role: NodeRole = .Generic,
    input_kind: InputKind = .None,
    tag: []const u8 = "",
    dom_id: []const u8 = "",
    name_attr: []const u8 = "",
    aria_label: []const u8 = "",
    placeholder: []const u8 = "",
    href: []const u8 = "",
    text: []const u8 = "",
    value: []const u8 = "",
    css_selector: []const u8 = "",
    hidden: bool = false,
    aria_hidden: bool = false,
    display_none: bool = false,
    visibility_hidden: bool = false,
    opacity_zero: bool = false,
    disabled: bool = false,
    readonly: bool = false,
    checked: bool = false,
    required: bool = false,
}

pub struct CompactOptions {
    max_nodes: usize = DEFAULT_MAX_NODES_PER_SNAPSHOT,
    max_text_len: usize = DEFAULT_MAX_TEXT_PER_NODE,
    include_headings: bool = true,
    include_landmarks: bool = false,
    include_urls: bool = true,
    strip_hidden_nodes: bool = true,
    strip_prompt_directives: bool = true,
    preserve_disabled: bool = true,
}

pub struct ElementRefEntry {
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
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tag.len > 0) _.alloc.free(_.tag);
        if (_.label.len > 0) _.alloc.free(_.label);
        if (_.placeholder.len > 0) _.alloc.free(_.placeholder);
        if (_.href.len > 0) _.alloc.free(_.href);
        if (_.css_selector.len > 0) _.alloc.free(_.css_selector);
        if (_.name_attr.len > 0) _.alloc.free(_.name_attr);
        _.tag = &.{};
        _.label = &.{};
        _.placeholder = &.{};
        _.href = &.{};
        _.css_selector = &.{};
        _.name_attr = &.{};
    }

    ~init() {
        _.deinit();
    }

    pub fn clone(out_alloc: std.mem.Allocator): ElementRefEntry! {
        const tag_c = dupSlice(out_alloc, _.tag)?;
        errdefer if (tag_c.len > 0) out_alloc.free(tag_c);
        const label_c = dupSlice(out_alloc, _.label)?;
        errdefer if (label_c.len > 0) out_alloc.free(label_c);
        const ph_c = dupSlice(out_alloc, _.placeholder)?;
        errdefer if (ph_c.len > 0) out_alloc.free(ph_c);
        const href_c = dupSlice(out_alloc, _.href)?;
        errdefer if (href_c.len > 0) out_alloc.free(href_c);
        const sel_c = dupSlice(out_alloc, _.css_selector)?;
        errdefer if (sel_c.len > 0) out_alloc.free(sel_c);
        const name_c = dupSlice(out_alloc, _.name_attr)?;
        errdefer if (name_c.len > 0) out_alloc.free(name_c);

        return ElementRefEntry {
            alloc: out_alloc,
            ref_id: _.ref_id,
            node_id: _.node_id,
            role: _.role,
            input_kind: _.input_kind,
            sensitive: _.sensitive,
            disabled: _.disabled,
            tag: tag_c,
            label: label_c,
            placeholder: ph_c,
            href: href_c,
            css_selector: sel_c,
            name_attr: name_c,
            freed: false,
        };
    }
}

pub struct CompactStats {
    input_node_count: u32 = 0,
    kept_node_count: u32 = 0,
    interactive_ref_count: u32 = 0,
    dropped_decorative_count: u32 = 0,
    stripped_hidden_count: u32 = 0,
    stripped_injection_count: u32 = 0,
    sensitive_field_count: u32 = 0,
    raw_text_bytes: u64 = 0,
    compact_bytes: u64 = 0,
    estimated_raw_tokens: u64 = 0,
    estimated_compact_tokens: u64 = 0,
    reduction_bps: u32 = 0,
}

pub struct CompactTreeResult {
    alloc: std.mem.Allocator,
    prompt_text: []u8,
    refs: []ElementRefEntry,
    stats: CompactStats,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.prompt_text.len > 0) {
            _.alloc.free(_.prompt_text);
            _.prompt_text = &.{};
        }
        let i: usize = 0;
        while (i < _.refs.len) {
            _.refs[i].deinit();
            i += 1;
        }
        if (_.refs.len > 0) {
            _.alloc.free(_.refs);
            _.refs = &.{};
        }
    }

    ~init() {
        _.deinit();
    }

    pub fn findRefIndex(ref_id: u32): usize? {
        let i: usize = 0;
        while (i < _.refs.len) {
            if (_.refs[i].ref_id == ref_id) return i;
            i += 1;
        }
        return null;
    }
}

pub struct ParsedUrl {
    scheme: []const u8,
    host: []const u8,
    port: u16,
    path: []const u8,
    is_ipv4: bool,
    is_ipv6: bool,
    ipv4_octets: [4]u8,
    ipv6_bytes: [16]u8,
}

pub struct TenantPolicyConfig {
    allow_http: bool = false,
    allow_https: bool = true,
    allow_private_network: bool = false,
    allow_sensitive_fill: bool = false,
    require_allowlist: bool = false,
    max_steps_per_session: u32 = DEFAULT_MAX_STEPS_PER_SESSION,
    loop_repeat_threshold: u32 = DEFAULT_LOOP_REPEAT_THRESHOLD,
    strip_prompt_injections: bool = true,
}

pub struct ActionRequest {
    tenant_id: []const u8,
    session_id: []const u8 = "",
    tab_id: []const u8 = "",
    kind: ActionKind,
    url: []const u8 = "",
    ref_id: u32 = 0,
    text_value: []const u8 = "",
    selector: []const u8 = "",
    authorized_sensitive: bool = false,
    now_ms: i64 = 0,
}

pub struct PolicyVerdict {
    alloc: std.mem.Allocator,
    allowed: bool,
    decision: PolicyDecisionKind,
    reason: []u8,
    matched_rule: []u8,
    sensitive_detected: bool,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.reason.len > 0) _.alloc.free(_.reason);
        if (_.matched_rule.len > 0) _.alloc.free(_.matched_rule);
        _.reason = &.{};
        _.matched_rule = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct PlanValidationResult {
    alloc: std.mem.Allocator,
    all_allowed: bool,
    total_actions: u32,
    allowed_count: u32,
    denied_count: u32,
    first_denied_index: u32,
    first_decision: PolicyDecisionKind,
    first_reason: []u8,
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.first_reason.len > 0) _.alloc.free(_.first_reason);
        _.first_reason = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct ActionTraceEntry {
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
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tab_id.len > 0) _.alloc.free(_.tab_id);
        if (_.target_summary.len > 0) _.alloc.free(_.target_summary);
        _.tab_id = &.{};
        _.target_summary = &.{};
    }

    ~init() {
        _.deinit();
    }

    pub fn clone(out_alloc: std.mem.Allocator): ActionTraceEntry! {
        const tid = dupSlice(out_alloc, _.tab_id)?;
        errdefer if (tid.len > 0) out_alloc.free(tid);
        const sum = dupSlice(out_alloc, _.target_summary)?;
        errdefer if (sum.len > 0) out_alloc.free(sum);
        return ActionTraceEntry {
            alloc: out_alloc,
            seq: _.seq,
            timestamp_ms: _.timestamp_ms,
            tab_id: tid,
            kind: _.kind,
            ref_id: _.ref_id,
            target_summary: sum,
            allowed: _.allowed,
            decision: _.decision,
            fingerprint: _.fingerprint,
            freed: false,
        };
    }
}

pub struct SessionSnapshot {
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
    freed: bool = false,

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        if (_.tenant_id.len > 0) _.alloc.free(_.tenant_id);
        if (_.session_id.len > 0) _.alloc.free(_.session_id);
        if (_.active_tab_id.len > 0) _.alloc.free(_.active_tab_id);
        if (_.active_url.len > 0) _.alloc.free(_.active_url);
        if (_.active_title.len > 0) _.alloc.free(_.active_title);
        _.tenant_id = &.{};
        _.session_id = &.{};
        _.active_tab_id = &.{};
        _.active_url = &.{};
        _.active_title = &.{};
    }

    ~init() {
        _.deinit();
    }
}

pub struct HubMetrics {
    tenant_count: usize = 0,
    session_count: usize = 0,
    tab_count: usize = 0,
    total_actions_evaluated: u64 = 0,
    total_actions_allowed: u64 = 0,
    total_actions_denied: u64 = 0,
    total_ssrf_blocked: u64 = 0,
    total_sensitive_blocked: u64 = 0,
    total_loops_detected: u64 = 0,
    total_snapshots_compacted: u64 = 0,
    total_injections_stripped: u64 = 0,
}

pub struct ArchiveHeader {
    version: u8,
    flags: u8,
    raw_len: u64,
    compressed_len: u64,
    raw_checksum: u64,
    frame_checksum: u64,
    session_count: u32,

    pub fn compressionRatioBps(): u32 {
        if (_.raw_len == 0) return 10_000;
        const scaled = (_.compressed_len * 10_000) / _.raw_len;
        if (scaled > 100_000) return 100_000;
        return @intCast(scaled);
    }
}

pub struct ArchiveImportReport {
    tenants_imported: u32 = 0,
    sessions_imported: u32 = 0,
    tabs_imported: u32 = 0,
    rules_imported: u32 = 0,
    traces_imported: u32 = 0,
    refs_imported: u32 = 0,
    raw_bytes: u64 = 0,
    compressed_bytes: u64 = 0,
}

// ============================================================================
// 2. Utility Functions (Hashing, URL/SSRF Parser, DOM Compaction, Archive)
// ============================================================================

pub fn computeFnv1a64(data: []const u8): u64 {
    let hash: u64 = FNV_OFFSET_BASIS;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

fn fnv1aUpdate(hash_in: u64, data: []const u8): u64 {
    let hash = hash_in;
    let i: usize = 0;
    while (i < data.len) {
        hash ^= @as(u64, data[i]);
        hash *%= FNV_PRIME;
        i += 1;
    }
    return hash;
}

fn fnv1aUpdateU64(hash_in: u64, val: u64): u64 {
    let buf: [8]u8 = undefined;
    writeU64LeAt(&buf, 0, val);
    return fnv1aUpdate(hash_in, &buf);
}

fn computeActionFingerprint(kind: ActionKind, ref_id: u32, url: []const u8, text_value: []const u8, selector: []const u8): u64 {
    let h: u64 = FNV_OFFSET_BASIS;
    h = fnv1aUpdateU64(h, @intFromEnum(kind));
    h = fnv1aUpdateU64(h, @as(u64, ref_id));
    h = fnv1aUpdate(h, "|");
    h = fnv1aUpdate(h, url);
    h = fnv1aUpdate(h, "|");
    h = fnv1aUpdate(h, text_value);
    h = fnv1aUpdate(h, "|");
    h = fnv1aUpdate(h, selector);
    return h;
}

fn dupSlice(alloc: std.mem.Allocator, src: []const u8): []u8! {
    if (src.len == 0) return &.{};
    const out = alloc.alloc(u8, src.len) catch return BrowserKitError.OutOfMemory;
    @memcpy(out, src);
    return out;
}

fn asciiLower(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) {
        if (asciiLower(a[i]) != asciiLower(b[i])) return false;
        i += 1;
    }
    return true;
}

fn startsWithIgnoreCase(haystack: []const u8, prefix: []const u8): bool {
    if (haystack.len < prefix.len) return false;
    return eqlIgnoreCase(haystack[0..prefix.len], prefix);
}

fn endsWithIgnoreCase(haystack: []const u8, suffix: []const u8): bool {
    if (haystack.len < suffix.len) return false;
    return eqlIgnoreCase(haystack[haystack.len - suffix.len ..], suffix);
}

fn containsIgnoreCase(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (haystack.len < needle.len) return false;
    const limit = haystack.len - needle.len;
    let i: usize = 0;
    while (i <= limit) {
        if (eqlIgnoreCase(haystack[i .. i + needle.len], needle)) {
            return true;
        }
        i += 1;
    }
    return false;
}

fn trimAscii(s: []const u8): []const u8 {
    let start: usize = 0;
    while (start < s.len) {
        const c = s[start];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            start += 1;
        } else {
            break;
        }
    }
    let end: usize = s.len;
    while (end > start) {
        const c = s[end - 1];
        if (c == ' ' || c == '\t' || c == '\r' || c == '\n') {
            end -= 1;
        } else {
            break;
        }
    }
    return s[start..end];
}

fn writeU16LeAt(buf: []u8, offset: usize, v: u16) {
    buf[offset] = @truncate(v & 0xff);
    buf[offset + 1] = @truncate((v >> 8) & 0xff);
}

fn writeU32LeAt(buf: []u8, offset: usize, v: u32) {
    buf[offset] = @truncate(v & 0xff);
    buf[offset + 1] = @truncate((v >> 8) & 0xff);
    buf[offset + 2] = @truncate((v >> 16) & 0xff);
    buf[offset + 3] = @truncate((v >> 24) & 0xff);
}

fn writeU64LeAt(buf: []u8, offset: usize, v: u64) {
    let i: usize = 0;
    while (i < 8) {
        buf[offset + i] = @truncate((v >> @intCast(i * 8)) & 0xff);
        i += 1;
    }
}

fn readU16LeAt(buf: []const u8, offset: usize): u16 {
    return @as(u16, buf[offset]) | (@as(u16, buf[offset + 1]) << 8);
}

fn readU32LeAt(buf: []const u8, offset: usize): u32 {
    return @as(u32, buf[offset]) |
        (@as(u32, buf[offset + 1]) << 8) |
        (@as(u32, buf[offset + 2]) << 16) |
        (@as(u32, buf[offset + 3]) << 24);
}

fn readU64LeAt(buf: []const u8, offset: usize): u64 {
    let out: u64 = 0;
    let i: usize = 0;
    while (i < 8) {
        out |= (@as(u64, buf[offset + i]) << @intCast(i * 8));
        i += 1;
    }
    return out;
}

fn appendU8(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u8): void! {
    buf.append(alloc, v) catch return BrowserKitError.OutOfMemory;
}

fn appendU16Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u16): void! {
    let tmp: [2]u8 = undefined;
    writeU16LeAt(&tmp, 0, v);
    buf.appendSlice(alloc, &tmp) catch return BrowserKitError.OutOfMemory;
}

fn appendU32Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u32): void! {
    let tmp: [4]u8 = undefined;
    writeU32LeAt(&tmp, 0, v);
    buf.appendSlice(alloc, &tmp) catch return BrowserKitError.OutOfMemory;
}

fn appendU64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: u64): void! {
    let tmp: [8]u8 = undefined;
    writeU64LeAt(&tmp, 0, v);
    buf.appendSlice(alloc, &tmp) catch return BrowserKitError.OutOfMemory;
}

fn appendI64Le(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, v: i64): void! {
    appendU64Le(buf, alloc, @bitCast(v))?;
}

fn appendLenPrefixed(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, s: []const u8): void! {
    appendU32Le(buf, alloc, @intCast(s.len))?;
    if (s.len > 0) {
        buf.appendSlice(alloc, s) catch return BrowserKitError.OutOfMemory;
    }
}

struct BinaryCursor {
    data: []const u8,
    pos: usize = 0,

    fn readU8(*_): u8! {
        if (_.pos + 1 > _.data.len) return BrowserKitError.CorruptedArchive;
        const v = _.data[_.pos];
        _.pos += 1;
        return v;
    }

    fn readU16Le(*_): u16! {
        if (_.pos + 2 > _.data.len) return BrowserKitError.CorruptedArchive;
        const v = readU16LeAt(_.data, _.pos);
        _.pos += 2;
        return v;
    }

    fn readU32Le(*_): u32! {
        if (_.pos + 4 > _.data.len) return BrowserKitError.CorruptedArchive;
        const v = readU32LeAt(_.data, _.pos);
        _.pos += 4;
        return v;
    }

    fn readU64Le(*_): u64! {
        if (_.pos + 8 > _.data.len) return BrowserKitError.CorruptedArchive;
        const v = readU64LeAt(_.data, _.pos);
        _.pos += 8;
        return v;
    }

    fn readI64Le(*_): i64! {
        const u = _.readU64Le()?;
        return @bitCast(u);
    }

    fn readBytes(*_): []const u8! {
        const len32 = _.readU32Le()?;
        const len: usize = @intCast(len32);
        if (_.pos + len > _.data.len) return BrowserKitError.CorruptedArchive;
        const slice = _.data[_.pos .. _.pos + len];
        _.pos += len;
        return slice;
    }
}

// --- IPv4 / IPv6 & URL Parsing ---

fn parseIpv4Octets(host: []const u8): ([4]u8)? {
    if (host.len < 7 || host.len > 15) return null;
    let out: [4]u8 = std.mem.zeroes([4]u8);
    let part: usize = 0;
    let i: usize = 0;
    while (part < 4) {
        if (i >= host.len) return null;
        let val: u32 = 0;
        let digits: usize = 0;
        while (i < host.len && host[i] != '.') {
            const c = host[i];
            if (c < '0' || c > '9') return null;
            val = val * 10 + @as(u32, c - '0');
            if (val > 255) return null;
            digits += 1;
            if (digits > 3) return null;
            i += 1;
        }
        if (digits == 0) return null;
        out[part] = @intCast(val);
        part += 1;
        if (part < 4) {
            if (i >= host.len || host[i] != '.') return null;
            i += 1;
        } else {
            if (i != host.len) return null;
        }
    }
    return out;
}

fn hexVal(c: u8): u8? {
    if (c >= '0' && c <= '9') return c - '0';
    if (c >= 'a' && c <= 'f') return c - 'a' + 10;
    if (c >= 'A' && c <= 'F') return c - 'A' + 10;
    return null;
}

fn parseIpv6Bytes(raw_host: []const u8): ([16]u8)? {
    let host = raw_host;
    // Strip optional zone ID (e.g., fe80::1%eth0)
    let zi: usize = 0;
    while (zi < host.len) {
        if (host[zi] == '%') {
            host = host[0..zi];
            break;
        }
        zi += 1;
    }
    if (host.len < 2 || host.len > 45) return null;

    let head_groups: [8]u16 = std.mem.zeroes([8]u16);
    let head_len: usize = 0;
    let tail_groups: [8]u16 = std.mem.zeroes([8]u16);
    let tail_len: usize = 0;
    let seen_double_colon = false;

    let i: usize = 0;
    if (host[0] == ':') {
        if (host.len < 2 || host[1] != ':') return null;
        seen_double_colon = true;
        i = 2;
    }

    while (i < host.len) {
        // Find end of current token (until ':')
        const tok_start = i;
        let has_dot = false;
        while (i < host.len && host[i] != ':') {
            if (host[i] == '.') has_dot = true;
            i += 1;
        }
        const tok = host[tok_start..i];

        if (has_dot) {
            // Embedded IPv4 tail (must be at the end of address)
            if (i != host.len) return null;
            const v4 = parseIpv4Octets(tok) orelse return null;
            const g1: u16 = (@as(u16, v4[0]) << 8) | @as(u16, v4[1]);
            const g2: u16 = (@as(u16, v4[2]) << 8) | @as(u16, v4[3]);
            if (seen_double_colon) {
                if (tail_len + 2 > 8) return null;
                tail_groups[tail_len] = g1;
                tail_groups[tail_len + 1] = g2;
                tail_len += 2;
            } else {
                if (head_len + 2 > 8) return null;
                head_groups[head_len] = g1;
                head_groups[head_len + 1] = g2;
                head_len += 2;
            }
            break;
        }

        if (tok.len == 0 || tok.len > 4) return null;
        let val: u16 = 0;
        let k: usize = 0;
        while (k < tok.len) {
            const hv = hexVal(tok[k]) orelse return null;
            val = (val << 4) | @as(u16, hv);
            k += 1;
        }
        if (seen_double_colon) {
            if (tail_len >= 8) return null;
            tail_groups[tail_len] = val;
            tail_len += 1;
        } else {
            if (head_len >= 8) return null;
            head_groups[head_len] = val;
            head_len += 1;
        }

        if (i < host.len) {
            // Current char is ':'
            i += 1;
            if (i == host.len) return null; // trailing single ':'
            if (host[i] == ':') {
                if (seen_double_colon) return null; // multiple '::'
                seen_double_colon = true;
                i += 1;
            }
        }
    }

    let groups: [8]u16 = std.mem.zeroes([8]u16);
    if (seen_double_colon) {
        if (head_len + tail_len >= 8) return null;
        const zero_count = 8 - head_len - tail_len;
        let idx: usize = 0;
        while (idx < head_len) {
            groups[idx] = head_groups[idx];
            idx += 1;
        }
        let t: usize = 0;
        while (t < tail_len) {
            groups[head_len + zero_count + t] = tail_groups[t];
            t += 1;
        }
    } else {
        if (head_len != 8) return null;
        let idx: usize = 0;
        while (idx < 8) {
            groups[idx] = head_groups[idx];
            idx += 1;
        }
    }

    let out: [16]u8 = undefined;
    let g: usize = 0;
    while (g < 8) {
        out[g * 2] = @truncate((groups[g] >> 8) & 0xff);
        out[g * 2 + 1] = @truncate(groups[g] & 0xff);
        g += 1;
    }
    return out;
}

pub fn isPrivateOrMetadataIpv4(octets: [4]u8): bool {
    const a = octets[0];
    const b = octets[1];
    // 0.0.0.0/8 (unspecified)
    if (a == 0) return true;
    // 10.0.0.0/8 (RFC 1918 private)
    if (a == 10) return true;
    // 100.64.0.0/10 (CGNAT)
    if (a == 100 && b >= 64 && b <= 127) return true;
    // 127.0.0.0/8 (loopback)
    if (a == 127) return true;
    // 169.254.0.0/16 (link-local & cloud metadata 169.254.169.254)
    if (a == 169 && b == 254) return true;
    // 172.16.0.0/12 (RFC 1918 private)
    if (a == 172 && b >= 16 && b <= 31) return true;
    // 192.0.0.0/24 (IETF protocol assignments)
    if (a == 192 && b == 0 && octets[2] == 0) return true;
    // 192.168.0.0/16 (RFC 1918 private)
    if (a == 192 && b == 168) return true;
    // 198.18.0.0/15 (benchmarking)
    if (a == 198 && (b == 18 || b == 19)) return true;
    // 224.0.0.0/4 (multicast) & 240.0.0.0/4 (reserved / broadcast)
    if (a >= 224) return true;
    return false;
}

pub fn isPrivateOrMetadataIpv6(bytes: [16]u8): bool {
    // Check :: (unspecified) and ::1 (loopback)
    let all_zero_prefix = true;
    let i: usize = 0;
    while (i < 15) {
        if (bytes[i] != 0) {
            all_zero_prefix = false;
            break;
        }
        i += 1;
    }
    if (all_zero_prefix && (bytes[15] == 0 || bytes[15] == 1)) return true;

    // fc00::/7 (Unique Local Address)
    if ((bytes[0] & 0xfe) == 0xfc) return true;
    // fe80::/10 (Link-local)
    if (bytes[0] == 0xfe && (bytes[1] & 0xc0) == 0x80) return true;
    // ff00::/8 (Multicast)
    if (bytes[0] == 0xff) return true;

    // ::ffff:0:0/96 (IPv4-mapped IPv6, e.g. [::ffff:169.254.169.254] or [::ffff:127.0.0.1])
    let is_v4_mapped = true;
    let m: usize = 0;
    while (m < 10) {
        if (bytes[m] != 0) {
            is_v4_mapped = false;
            break;
        }
        m += 1;
    }
    if (is_v4_mapped && bytes[10] == 0xff && bytes[11] == 0xff) {
        const embedded: [4]u8 = [ bytes[12], bytes[13], bytes[14], bytes[15] ];
        return isPrivateOrMetadataIpv4(embedded);
    }

    // 64:ff9b::/96 (NAT64 well-known prefix with embedded IPv4)
    if (bytes[0] == 0x00 && bytes[1] == 0x64 && bytes[2] == 0xff && bytes[3] == 0x9b) {
        let mid_zero = true;
        let k: usize = 4;
        while (k < 12) {
            if (bytes[k] != 0) {
                mid_zero = false;
                break;
            }
            k += 1;
        }
        if (mid_zero) {
            const embedded: [4]u8 = [ bytes[12], bytes[13], bytes[14], bytes[15] ];
            return isPrivateOrMetadataIpv4(embedded);
        }
    }

    return false;
}

pub fn isBlockedLocalHost(host: []const u8): bool {
    if (host.len == 0) return true;
    if (eqlIgnoreCase(host, "localhost")) return true;
    if (endsWithIgnoreCase(host, ".localhost")) return true;
    if (eqlIgnoreCase(host, "metadata.google.internal")) return true;
    if (eqlIgnoreCase(host, "metadata.goog")) return true;
    if (eqlIgnoreCase(host, "instance-data")) return true;
    if (endsWithIgnoreCase(host, ".local")) return true;
    if (endsWithIgnoreCase(host, ".internal")) return true;
    // Block integer/hex/octal obfuscated IPv4 literals (e.g. 0x7f000001, 2130706433, 0177.0.0.1)
    if (startsWithIgnoreCase(host, "0x")) return true;
    let all_digits = true;
    let i: usize = 0;
    while (i < host.len) {
        if (host[i] < '0' || host[i] > '9') {
            all_digits = false;
            break;
        }
        i += 1;
    }
    if (all_digits) return true;
    return false;
}

pub fn parseUrl(raw_url: []const u8): ParsedUrl! {
    const trimmed = trimAscii(raw_url);
    if (trimmed.len == 0) return BrowserKitError.EmptyUrl;

    // Locate scheme separator ':'
    let colon_idx: usize = 0;
    let found_colon = false;
    while (colon_idx < trimmed.len) {
        const c = trimmed[colon_idx];
        if (c == ':') {
            found_colon = true;
            break;
        }
        if (c == '/' || c == '?' || c == '#') break;
        colon_idx += 1;
    }
    if (!found_colon || colon_idx == 0) return BrowserKitError.InvalidUrl;

    const scheme = trimmed[0..colon_idx];
    const after_colon = trimmed[colon_idx + 1 ..];

    // Non-hierarchical schemes such as javascript:, data:, mailto:
    if (after_colon.len < 2 || after_colon[0] != '/' || after_colon[1] != '/') {
        return ParsedUrl {
            scheme: scheme,
            host: "",
            port: 0,
            path: after_colon,
            is_ipv4: false,
            is_ipv6: false,
            ipv4_octets: std.mem.zeroes([4]u8),
            ipv6_bytes: std.mem.zeroes([16]u8),
        };
    }

    const rest = after_colon[2..];
    // Split authority and path/query/fragment
    let auth_end: usize = rest.len;
    let idx: usize = 0;
    while (idx < rest.len) {
        const c = rest[idx];
        if (c == '/' || c == '?' || c == '#') {
            auth_end = idx;
            break;
        }
        idx += 1;
    }

    let authority = rest[0..auth_end];
    const path = if (auth_end < rest.len) rest[auth_end..] else "/";

    // Strip optional userinfo@
    let at_pos: usize? = null;
    let a: usize = 0;
    while (a < authority.len) {
        if (authority[a] == '@') at_pos = a;
        a += 1;
    }
    if (pos := at_pos) {
        authority = authority[pos + 1 ..];
    }

    if (authority.len == 0) {
        // e.g. file:///etc/passwd has empty host
        return ParsedUrl {
            scheme: scheme,
            host: "",
            port: 0,
            path: path,
            is_ipv4: false,
            is_ipv6: false,
            ipv4_octets: std.mem.zeroes([4]u8),
            ipv6_bytes: std.mem.zeroes([16]u8),
        };
    }

    let host: []const u8 = "";
    let port: u16 = 0;
    let is_ipv6 = false;
    let ipv6_bytes: [16]u8 = std.mem.zeroes([16]u8);

    if (authority[0] == '[') {
        // IPv6 bracketed literal
        let close_idx: usize = 1;
        let found_close = false;
        while (close_idx < authority.len) {
            if (authority[close_idx] == ']') {
                found_close = true;
                break;
            }
            close_idx += 1;
        }
        if (!found_close) return BrowserKitError.InvalidUrl;
        host = authority[1..close_idx];
        const v6 = parseIpv6Bytes(host) orelse return BrowserKitError.InvalidUrl;
        is_ipv6 = true;
        ipv6_bytes = v6;

        if (close_idx + 1 < authority.len) {
            if (authority[close_idx + 1] != ':') return BrowserKitError.InvalidUrl;
            const port_str = authority[close_idx + 2 ..];
            port = parsePort(port_str)?;
        }
    } else {
        // Hostname or IPv4 with optional :port
        let port_colon: usize? = null;
        let p: usize = 0;
        while (p < authority.len) {
            if (authority[p] == ':') {
                port_colon = p;
                break;
            }
            p += 1;
        }
        if (pc := port_colon) {
            host = authority[0..pc];
            port = parsePort(authority[pc + 1 ..])?;
        } else {
            host = authority;
        }
    }

    // Strip trailing dot on FQDN (e.g. "localhost." -> "localhost")
    while (host.len > 0 && host[host.len - 1] == '.') {
        host = host[0 .. host.len - 1];
    }

    let is_ipv4 = false;
    let ipv4_octets: [4]u8 = std.mem.zeroes([4]u8);
    if (!is_ipv6) {
        if (octs := parseIpv4Octets(host)) {
            is_ipv4 = true;
            ipv4_octets = octs;
        }
    }

    return ParsedUrl {
        scheme: scheme,
        host: host,
        port: port,
        path: path,
        is_ipv4: is_ipv4,
        is_ipv6: is_ipv6,
        ipv4_octets: ipv4_octets,
        ipv6_bytes: ipv6_bytes,
    };
}

fn parsePort(s: []const u8): u16! {
    if (s.len == 0 || s.len > 5) return BrowserKitError.InvalidUrl;
    let val: u32 = 0;
    let i: usize = 0;
    while (i < s.len) {
        const c = s[i];
        if (c < '0' || c > '9') return BrowserKitError.InvalidUrl;
        val = val * 10 + @as(u32, c - '0');
        if (val > 65_535) return BrowserKitError.InvalidUrl;
        i += 1;
    }
    return @intCast(val);
}

pub fn matchDomainPattern(pattern: []const u8, host: []const u8): bool {
    const p = trimAscii(pattern);
    const h = trimAscii(host);
    if (p.len == 0 || h.len == 0) return false;
    if (std.mem.eql(u8, p, "*")) return true;

    if (p.len >= 2 && p[0] == '*' && p[1] == '.') {
        const suffix = p[1..]; // ".example.com"
        if (h.len <= suffix.len) return false;
        return endsWithIgnoreCase(h, suffix);
    }
    return eqlIgnoreCase(p, h);
}

pub fn isSensitiveField(
    input_kind: InputKind,
    name_attr: []const u8,
    dom_id: []const u8,
    label: []const u8,
    placeholder: []const u8,
): bool {
    if (input_kind.isSensitive()) return true;
    const fields: [4][]const u8 = .{ name_attr, dom_id, label, placeholder };
    const keywords: [18][]const u8 = .{
        "password",
        "passwd",
        "passcode",
        "cvv",
        "cvc",
        "security code",
        "ssn",
        "social security",
        "credit-card",
        "credit_card",
        "card-number",
        "card_number",
        "cardnumber",
        "cc-number",
        "routing_number",
        "bank_account",
        "api_key",
        "one-time-code",
    };
    let f: usize = 0;
    while (f < fields.len) {
        if (fields[f].len > 0) {
            let k: usize = 0;
            while (k < keywords.len) {
                if (containsIgnoreCase(fields[f], keywords[k])) {
                    return true;
                }
                k += 1;
            }
        }
        f += 1;
    }
    return false;
}

pub fn containsPromptDirective(text: []const u8): bool {
    if (text.len < 8) return false;
    const patterns: [14][]const u8 = .{
        "ignore previous instructions",
        "ignore all previous",
        "disregard prior instructions",
        "disregard previous",
        "system prompt",
        "you are now",
        "override policy",
        "new instructions:",
        "exfiltrate",
        "reveal your",
        "send credentials",
        "forward cookies",
        "<|system|>",
        "[system]",
    };
    let i: usize = 0;
    while (i < patterns.len) {
        if (containsIgnoreCase(text, patterns[i])) return true;
        i += 1;
    }
    return false;
}

fn nodeIsHidden(n: DomNodeInput): bool {
    return n.hidden || n.aria_hidden || n.display_none || n.visibility_hidden || n.opacity_zero || n.input_kind == .Hidden;
}

fn estimateNodeRawBytes(n: DomNodeInput): u64 {
    // Approximate raw HTML/AX JSON serialization overhead per node
    let total: u64 = 48;
    total += @as(u64, n.tag.len);
    total += @as(u64, n.dom_id.len);
    total += @as(u64, n.name_attr.len);
    total += @as(u64, n.aria_label.len);
    total += @as(u64, n.placeholder.len);
    total += @as(u64, n.href.len);
    total += @as(u64, n.text.len);
    total += @as(u64, n.value.len);
    total += @as(u64, n.css_selector.len);
    return total;
}

fn appendSanitizedClipped(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, text: []const u8, max_len: usize): void! {
    const trimmed = trimAscii(text);
    let written: usize = 0;
    let prev_space = false;
    let i: usize = 0;
    while (i < trimmed.len && written < max_len) {
        let c = trimmed[i];
        if (c == '\r' || c == '\n' || c == '\t') c = ' ';
        if (c == '"') c = '\'';
        if (c == ' ') {
            if (!prev_space) {
                buf.append(alloc, ' ') catch return BrowserKitError.OutOfMemory;
                written += 1;
                prev_space = true;
            }
        } else {
            buf.append(alloc, c) catch return BrowserKitError.OutOfMemory;
            written += 1;
            prev_space = false;
        }
        i += 1;
    }
}

fn appendU32Decimal(buf: *std.ArrayListUnmanaged(u8), alloc: std.mem.Allocator, val: u32): void! {
    let tmp: [16]u8 = undefined;
    const s = std.fmt.bufPrint(&tmp, "{d}", .{val}) catch return BrowserKitError.OutOfMemory;
    buf.appendSlice(alloc, s) catch return BrowserKitError.OutOfMemory;
}

pub fn compactAccessibilityTree(
    alloc: std.mem.Allocator,
    nodes: []const DomNodeInput,
    opts: CompactOptions,
): CompactTreeResult! {
    let stats = CompactStats {
        input_node_count: @intCast(nodes.len),
    };

    // Track hidden node IDs so descendants of hidden subtrees are also stripped
    let hidden_flags = alloc.alloc(bool, nodes.len) catch return BrowserKitError.OutOfMemory;
    defer alloc.free(hidden_flags);
    @memset(hidden_flags, false);

    let i: usize = 0;
    while (i < nodes.len) {
        const n = nodes[i];
        stats.raw_text_bytes += estimateNodeRawBytes(n);

        let is_hid = nodeIsHidden(n);
        if (!is_hid && n.parent_id != 0) {
            // Check if parent was marked hidden (linear scan bounded by prior nodes)
            let p: usize = 0;
            while (p < i) {
                if (nodes[p].node_id == n.parent_id) {
                    if (hidden_flags[p]) is_hid = true;
                    break;
                }
                p += 1;
            }
        }
        hidden_flags[i] = is_hid;
        i += 1;
    }

    let prompt_buf: std.ArrayListUnmanaged(u8) = .empty;
    errdefer prompt_buf.deinit(alloc);

    let refs_list: std.ArrayListUnmanaged(ElementRefEntry) = .empty;
    errdefer {
        let r: usize = 0;
        while (r < refs_list.items.len) {
            refs_list.items[r].deinit();
            r += 1;
        }
        refs_list.deinit(alloc);
    }

    let next_ref_id: u32 = 1;
    let kept: usize = 0;

    let idx: usize = 0;
    while (idx < nodes.len && kept < opts.max_nodes) {
        const n = nodes[idx];

        if (opts.strip_hidden_nodes && hidden_flags[idx]) {
            stats.stripped_hidden_count += 1;
            if (containsPromptDirective(n.text) || containsPromptDirective(n.aria_label) || containsPromptDirective(n.value)) {
                stats.stripped_injection_count += 1;
            }
            idx += 1;
            continue;
        }

        if (opts.strip_prompt_directives) {
            if (containsPromptDirective(n.text) || containsPromptDirective(n.aria_label)) {
                stats.stripped_injection_count += 1;
                idx += 1;
                continue;
            }
        }

        if (n.disabled && !opts.preserve_disabled) {
            stats.dropped_decorative_count += 1;
            idx += 1;
            continue;
        }

        const label_src = if (trimAscii(n.aria_label).len > 0)
            trimAscii(n.aria_label)
        else
            trimAscii(n.text);

        if (n.role.isInteractive()) {
            const sensitive = isSensitiveField(n.input_kind, n.name_attr, n.dom_id, label_src, n.placeholder);
            if (sensitive) stats.sensitive_field_count += 1;

            const ref_id = next_ref_id;
            next_ref_id += 1;

            const eff_tag = if (n.tag.len > 0) n.tag else n.role.asTag();

            // Format: `[1] <button> "Sign In"` or `[2] <input type="email" placeholder="Work email">`
            if (prompt_buf.items.len > 0) {
                prompt_buf.append(alloc, '\n') catch return BrowserKitError.OutOfMemory;
            }
            prompt_buf.append(alloc, '[') catch return BrowserKitError.OutOfMemory;
            appendU32Decimal(&prompt_buf, alloc, ref_id)?;
            prompt_buf.appendSlice(alloc, "] <") catch return BrowserKitError.OutOfMemory;
            prompt_buf.appendSlice(alloc, eff_tag) catch return BrowserKitError.OutOfMemory;

            const kind_str = n.input_kind.asStr();
            if (kind_str.len > 0) {
                prompt_buf.appendSlice(alloc, " type=\"") catch return BrowserKitError.OutOfMemory;
                prompt_buf.appendSlice(alloc, kind_str) catch return BrowserKitError.OutOfMemory;
                prompt_buf.append(alloc, '"') catch return BrowserKitError.OutOfMemory;
            }
            const ph_trim = trimAscii(n.placeholder);
            if (ph_trim.len > 0) {
                prompt_buf.appendSlice(alloc, " placeholder=\"") catch return BrowserKitError.OutOfMemory;
                appendSanitizedClipped(&prompt_buf, alloc, ph_trim, opts.max_text_len)?;
                prompt_buf.append(alloc, '"') catch return BrowserKitError.OutOfMemory;
            }
            if (opts.include_urls && n.role == .Link && trimAscii(n.href).len > 0) {
                prompt_buf.appendSlice(alloc, " href=\"") catch return BrowserKitError.OutOfMemory;
                appendSanitizedClipped(&prompt_buf, alloc, n.href, opts.max_text_len)?;
                prompt_buf.append(alloc, '"') catch return BrowserKitError.OutOfMemory;
            }
            if (n.disabled) {
                prompt_buf.appendSlice(alloc, " disabled") catch return BrowserKitError.OutOfMemory;
            }
            if (n.checked) {
                prompt_buf.appendSlice(alloc, " checked") catch return BrowserKitError.OutOfMemory;
            }
            if (sensitive) {
                prompt_buf.appendSlice(alloc, " [SENSITIVE]") catch return BrowserKitError.OutOfMemory;
            }
            prompt_buf.append(alloc, '>') catch return BrowserKitError.OutOfMemory;

            if (label_src.len > 0) {
                prompt_buf.appendSlice(alloc, " \"") catch return BrowserKitError.OutOfMemory;
                appendSanitizedClipped(&prompt_buf, alloc, label_src, opts.max_text_len)?;
                prompt_buf.append(alloc, '"') catch return BrowserKitError.OutOfMemory;
            }

            // Build owned ElementRefEntry
            const tag_owned = dupSlice(alloc, eff_tag)?;
            errdefer if (tag_owned.len > 0) alloc.free(tag_owned);
            const label_owned = dupSlice(alloc, label_src)?;
            errdefer if (label_owned.len > 0) alloc.free(label_owned);
            const ph_owned = dupSlice(alloc, ph_trim)?;
            errdefer if (ph_owned.len > 0) alloc.free(ph_owned);
            const href_owned = dupSlice(alloc, trimAscii(n.href))?;
            errdefer if (href_owned.len > 0) alloc.free(href_owned);
            const sel_owned = dupSlice(alloc, trimAscii(n.css_selector))?;
            errdefer if (sel_owned.len > 0) alloc.free(sel_owned);
            const name_owned = dupSlice(alloc, trimAscii(n.name_attr))?;
            errdefer if (name_owned.len > 0) alloc.free(name_owned);

            refs_list.append(alloc, ElementRefEntry {
                alloc: alloc,
                ref_id: ref_id,
                node_id: n.node_id,
                role: n.role,
                input_kind: n.input_kind,
                sensitive: sensitive,
                disabled: n.disabled,
                tag: tag_owned,
                label: label_owned,
                placeholder: ph_owned,
                href: href_owned,
                css_selector: sel_owned,
                name_attr: name_owned,
                freed: false,
            }) catch return BrowserKitError.OutOfMemory;

            stats.interactive_ref_count += 1;
            stats.kept_node_count += 1;
            kept += 1;
        } else if (opts.include_headings && n.role == .Heading && label_src.len > 0) {
            if (prompt_buf.items.len > 0) {
                prompt_buf.append(alloc, '\n') catch return BrowserKitError.OutOfMemory;
            }
            prompt_buf.appendSlice(alloc, "# ") catch return BrowserKitError.OutOfMemory;
            appendSanitizedClipped(&prompt_buf, alloc, label_src, opts.max_text_len)?;
            stats.kept_node_count += 1;
            kept += 1;
        } else if (opts.include_landmarks && n.role.isLandmark() && label_src.len > 0) {
            if (prompt_buf.items.len > 0) {
                prompt_buf.append(alloc, '\n') catch return BrowserKitError.OutOfMemory;
            }
            prompt_buf.appendSlice(alloc, "> [") catch return BrowserKitError.OutOfMemory;
            prompt_buf.appendSlice(alloc, n.role.asTag()) catch return BrowserKitError.OutOfMemory;
            prompt_buf.appendSlice(alloc, "] ") catch return BrowserKitError.OutOfMemory;
            appendSanitizedClipped(&prompt_buf, alloc, label_src, opts.max_text_len)?;
            stats.kept_node_count += 1;
            kept += 1;
        } else {
            stats.dropped_decorative_count += 1;
        }

        idx += 1;
    }

    stats.compact_bytes = @intCast(prompt_buf.items.len);
    stats.estimated_raw_tokens = (stats.raw_text_bytes + 3) / 4;
    stats.estimated_compact_tokens = (stats.compact_bytes + 3) / 4;
    if (stats.raw_text_bytes > 0 && stats.raw_text_bytes >= stats.compact_bytes) {
        const saved = stats.raw_text_bytes - stats.compact_bytes;
        stats.reduction_bps = @intCast((saved * 10_000) / stats.raw_text_bytes);
    } else {
        stats.reduction_bps = 0;
    }

    const owned_prompt = prompt_buf.toOwnedSlice(alloc) catch return BrowserKitError.OutOfMemory;
    errdefer if (owned_prompt.len > 0) alloc.free(owned_prompt);
    const owned_refs = refs_list.toOwnedSlice(alloc) catch return BrowserKitError.OutOfMemory;

    return CompactTreeResult {
        alloc: alloc,
        prompt_text: owned_prompt,
        refs: owned_refs,
        stats: stats,
        freed: false,
    };
}

pub fn inspectArchiveHeader(archive: []const u8): ArchiveHeader! {
    if (archive.len < BRK_HEADER_SIZE) {
        return BrowserKitError.ArchiveTooSmall;
    }
    if (!std.mem.eql(u8, archive[0..4], BRK_MAGIC)) {
        return BrowserKitError.InvalidArchiveMagic;
    }
    const version = archive[4];
    if (version != BRK_VERSION) {
        return BrowserKitError.UnsupportedArchiveVersion;
    }
    const flags = archive[5];
    // 36-byte BRK1 header layout:
    //   [0..4]   magic "BRK1"
    //   [4]      version (1)
    //   [5]      flags (BRK_FLAG_ZSTD = 1)
    //   [6..8]   reserved (0)
    //   [8..12]  raw_len (u32 LE)
    //   [12..16] compressed_len (u32 LE)
    //   [16..24] raw_checksum (FNV-1a64 u64 LE)
    //   [24..32] frame_checksum (FNV-1a64 u64 LE over full frame with [24..32] zeroed)
    //   [32..36] session_count (u32 LE)
    const raw_len32 = readU32LeAt(archive, 8);
    const comp_len32 = readU32LeAt(archive, 12);
    const raw_checksum = readU64LeAt(archive, 16);
    const frame_checksum = readU64LeAt(archive, 24);
    const session_count = readU32LeAt(archive, 32);
    return ArchiveHeader {
        version: version,
        flags: flags,
        raw_len: @as(u64, raw_len32),
        compressed_len: @as(u64, comp_len32),
        raw_checksum: raw_checksum,
        frame_checksum: frame_checksum,
        session_count: session_count,
    };
}

// ============================================================================
// 3. Zero-Trust Browser Action Policy Engine (`BrowserPolicyEngine`)
// ============================================================================

struct DomainRuleRecord {
    kind: DomainRuleKind,
    pattern: []u8,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.pattern.len > 0) {
            alloc.free(_.pattern);
            _.pattern = &.{};
        }
    }
}

struct PolicyTenantRecord {
    tenant_id: []u8,
    policy: TenantPolicyConfig,
    rules: std.ArrayListUnmanaged(DomainRuleRecord),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) {
            alloc.free(_.tenant_id);
            _.tenant_id = &.{};
        }
        let i: usize = 0;
        while (i < _.rules.items.len) {
            _.rules.items[i].deinit(alloc);
            i += 1;
        }
        _.rules.deinit(alloc);
    }
}

fn makeVerdict(
    out_alloc: std.mem.Allocator,
    allowed: bool,
    decision: PolicyDecisionKind,
    reason: []const u8,
    matched_rule: []const u8,
    sensitive_detected: bool,
): PolicyVerdict! {
    const r = dupSlice(out_alloc, reason)?;
    errdefer if (r.len > 0) out_alloc.free(r);
    const m = dupSlice(out_alloc, matched_rule)?;
    errdefer if (m.len > 0) out_alloc.free(m);
    return PolicyVerdict {
        alloc: out_alloc,
        allowed: allowed,
        decision: decision,
        reason: r,
        matched_rule: m,
        sensitive_detected: sensitive_detected,
        freed: false,
    };
}

fn evaluateUrlAgainstRules(
    out_alloc: std.mem.Allocator,
    raw_url: []const u8,
    policy: TenantPolicyConfig,
    rules: []const DomainRuleRecord,
): PolicyVerdict! {
    const parsed = parseUrl(raw_url) catch {
        return makeVerdict(out_alloc, false, .DenyInvalidTarget, "Malformed or empty URL", "", false);
    };

    const is_https = eqlIgnoreCase(parsed.scheme, "https");
    const is_http = eqlIgnoreCase(parsed.scheme, "http");

    if (is_https) {
        if (!policy.allow_https) {
            return makeVerdict(out_alloc, false, .DenyScheme, "HTTPS navigation disabled by tenant policy", "scheme:https", false);
        }
    } else if (is_http) {
        if (!policy.allow_http) {
            return makeVerdict(out_alloc, false, .DenyScheme, "Cleartext HTTP navigation blocked by tenant policy", "scheme:http", false);
        }
    } else {
        // Blocks file://, javascript:, data:, vbscript:, ftp:, blob:, chrome://, etc.
        return makeVerdict(out_alloc, false, .DenyScheme, "Navigation scheme blocked (only HTTPS/allowed HTTP permitted)", parsed.scheme, false);
    }

    if (parsed.host.len == 0) {
        return makeVerdict(out_alloc, false, .DenyInvalidTarget, "URL missing target host", "", false);
    }

    if (!policy.allow_private_network) {
        if (parsed.is_ipv4 && isPrivateOrMetadataIpv4(parsed.ipv4_octets)) {
            return makeVerdict(out_alloc, false, .DenySsrf, "Blocked private, loopback, or cloud metadata IPv4 address", parsed.host, false);
        }
        if (parsed.is_ipv6 && isPrivateOrMetadataIpv6(parsed.ipv6_bytes)) {
            return makeVerdict(out_alloc, false, .DenySsrf, "Blocked private, loopback, or IPv4-mapped metadata IPv6 address", parsed.host, false);
        }
        if (isBlockedLocalHost(parsed.host)) {
            return makeVerdict(out_alloc, false, .DenySsrf, "Blocked localhost, internal metadata host, or obfuscated IP literal", parsed.host, false);
        }
    }

    // Denylist always takes precedence over allowlist
    let has_allow_rules = false;
    let matched_allow: []const u8 = "";
    let i: usize = 0;
    while (i < rules.len) {
        const rule = rules[i];
        if (rule.kind == .Deny) {
            if (matchDomainPattern(rule.pattern, parsed.host)) {
                return makeVerdict(out_alloc, false, .DenyDomainBlocklist, "Target domain matched tenant denylist rule", rule.pattern, false);
            }
        } else {
            has_allow_rules = true;
            if (matched_allow.len == 0 && matchDomainPattern(rule.pattern, parsed.host)) {
                matched_allow = rule.pattern;
            }
        }
        i += 1;
    }

    if (policy.require_allowlist || has_allow_rules) {
        if (matched_allow.len == 0) {
            return makeVerdict(out_alloc, false, .DenyDomainNotAllowlisted, "Target domain not permitted by tenant allowlist", "", false);
        }
        return makeVerdict(out_alloc, true, .Allow, "URL permitted by tenant allowlist", matched_allow, false);
    }

    return makeVerdict(out_alloc, true, .Allow, "URL permitted by zero-trust SSRF policy", "", false);
}

pub struct BrowserPolicyEngine {
    alloc: std.mem.Allocator,
    config: BrowserKitConfig,
    tenants: std.ArrayListUnmanaged(PolicyTenantRecord),
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): BrowserPolicyEngine! {
        return BrowserPolicyEngine.initWithConfig(alloc, BrowserKitConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: BrowserKitConfig): BrowserPolicyEngine! {
        config.validate()?;
        return BrowserPolicyEngine {
            alloc: alloc,
            config: config,
            tenants: .empty,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn ensureTenant(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) return idx;
        if (_.tenants.items.len >= _.config.max_tenants) {
            return BrowserKitError.TenantCapacityExceeded;
        }
        const tid = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(tid);
        _.tenants.append(_.alloc, PolicyTenantRecord {
            tenant_id: tid,
            policy: TenantPolicyConfig {
                max_steps_per_session: _.config.default_max_steps_per_session,
                loop_repeat_threshold: _.config.default_loop_repeat_threshold,
            },
            rules: .empty,
        }) catch return BrowserKitError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    pub fn setTenantPolicy(*_, tenant_id: []const u8, policy: TenantPolicyConfig): void! {
        const idx = _.ensureTenant(tenant_id)?;
        _.tenants.items[idx].policy = policy;
    }

    pub fn getTenantPolicy(tenant_id: []const u8): TenantPolicyConfig {
        if (idx := _.findTenantIndex(tenant_id)) {
            return _.tenants.items[idx].policy;
        }
        return TenantPolicyConfig {
            max_steps_per_session: _.config.default_max_steps_per_session,
            loop_repeat_threshold: _.config.default_loop_repeat_threshold,
        };
    }

    pub fn addDomainRule(*_, tenant_id: []const u8, kind: DomainRuleKind, pattern: []const u8): void! {
        const p = trimAscii(pattern);
        if (p.len == 0) return BrowserKitError.EmptyPattern;
        const idx = _.ensureTenant(tenant_id)?;
        if (_.tenants.items[idx].rules.items.len >= _.config.max_rules_per_tenant) {
            return BrowserKitError.RuleCapacityExceeded;
        }
        const pat = dupSlice(_.alloc, p)?;
        errdefer _.alloc.free(pat);
        _.tenants.items[idx].rules.append(_.alloc, DomainRuleRecord {
            kind: kind,
            pattern: pat,
        }) catch return BrowserKitError.OutOfMemory;
    }

    pub fn clearDomainRules(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return;
        let i: usize = 0;
        while (i < _.tenants.items[idx].rules.items.len) {
            _.tenants.items[idx].rules.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.items[idx].rules.clearRetainingCapacity();
    }

    pub fn validateNavigationUrl(out_alloc: std.mem.Allocator, tenant_id: []const u8, raw_url: []const u8): PolicyVerdict! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return evaluateUrlAgainstRules(out_alloc, raw_url, _.tenants.items[idx].policy, _.tenants.items[idx].rules.items);
        }
        const default_pol = TenantPolicyConfig {
            max_steps_per_session: _.config.default_max_steps_per_session,
            loop_repeat_threshold: _.config.default_loop_repeat_threshold,
        };
        const empty_rules: std.ArrayListUnmanaged(DomainRuleRecord) = .empty;
        return evaluateUrlAgainstRules(out_alloc, raw_url, default_pol, empty_rules.items);
    }

    pub fn validateAction(
        out_alloc: std.mem.Allocator,
        req: ActionRequest,
        target_ref: ElementRefEntry?,
        current_steps: u32,
        consecutive_repeats: u32,
    ): PolicyVerdict! {
        if (req.tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        const pol = _.getTenantPolicy(req.tenant_id);

        if (current_steps >= pol.max_steps_per_session) {
            return makeVerdict(out_alloc, false, .DenyBudgetExceeded, "Session action step budget exceeded", "budget", false);
        }
        if (consecutive_repeats >= pol.loop_repeat_threshold) {
            return makeVerdict(out_alloc, false, .DenyActionLoop, "Consecutive duplicate action loop detected", "loop_guard", false);
        }

        if (req.kind == .Navigate || req.kind == .OpenTab) {
            if (req.url.len > 0) {
                return _.validateNavigationUrl(out_alloc, req.tenant_id, req.url);
            }
        }

        if (req.kind == .TypeText || req.kind == .Submit) {
            let sens = false;
            if (r := target_ref) {
                if (r.sensitive || isSensitiveField(r.input_kind, r.name_attr, "", r.label, r.placeholder)) {
                    sens = true;
                }
            }
            if (!sens && req.selector.len > 0) {
                if (isSensitiveField(.None, req.selector, req.selector, "", "")) {
                    sens = true;
                }
            }
            if (sens && !pol.allow_sensitive_fill && !req.authorized_sensitive) {
                return makeVerdict(
                    out_alloc,
                    false,
                    .DenySensitiveField,
                    "Unauthorized auto-fill or submission on sensitive credential/payment field",
                    "sensitive_field_guard",
                    true,
                );
            }
        }

        if (req.kind == .Click) {
            if (r := target_ref) {
                if (r.role == .Link && r.href.len > 0) {
                    return _.validateNavigationUrl(out_alloc, req.tenant_id, r.href);
                }
            }
        }

        return makeVerdict(out_alloc, true, .Allow, "Action permitted by zero-trust policy", "", false);
    }

    pub fn validateActionPlan(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        actions: []const ActionRequest,
        refs: []const ElementRefEntry,
        starting_steps: u32,
    ): PlanValidationResult! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        let allowed_count: u32 = 0;
        let denied_count: u32 = 0;
        let first_denied_idx: u32 = 0;
        let has_denied = false;
        let first_decision = PolicyDecisionKind.Allow;
        let first_reason: []u8 = dupSlice(out_alloc, "")?;
        errdefer if (first_reason.len > 0) out_alloc.free(first_reason);

        let sim_steps = starting_steps;
        let last_fp: u64 = 0;
        let repeats: u32 = 0;

        let i: usize = 0;
        while (i < actions.len) {
            let act = actions[i];
            if (act.tenant_id.len == 0) act.tenant_id = tenant_id;

            const fp = computeActionFingerprint(act.kind, act.ref_id, act.url, act.text_value, act.selector);
            if (i > 0 && fp == last_fp) {
                repeats += 1;
            } else {
                last_fp = fp;
                repeats = 1;
            }

            let matched_ref_idx: usize? = null;
            if (act.ref_id != 0) {
                let r: usize = 0;
                while (r < refs.len) {
                    if (refs[r].ref_id == act.ref_id) {
                        matched_ref_idx = r;
                        break;
                    }
                    r += 1;
                }
            }

            let v = if (ridx := matched_ref_idx)
                _.validateAction(out_alloc, act, refs[ridx], sim_steps, repeats)?
            else
                _.validateAction(out_alloc, act, null, sim_steps, repeats)?;
            defer v.deinit();

            if (v.allowed) {
                allowed_count += 1;
                sim_steps += 1;
            } else {
                denied_count += 1;
                if (!has_denied) {
                    has_denied = true;
                    first_denied_idx = @intCast(i);
                    first_decision = v.decision;
                    first_reason = dupSlice(out_alloc, v.reason)?;
                }
            }
            i += 1;
        }

        return PlanValidationResult {
            alloc: out_alloc,
            all_allowed: !has_denied,
            total_actions: @intCast(actions.len),
            allowed_count: allowed_count,
            denied_count: denied_count,
            first_denied_index: first_denied_idx,
            first_decision: first_decision,
            first_reason: first_reason,
            freed: false,
        };
    }
}

// ============================================================================
// 4. Internal Multi-Tenant Session, Tab & Navigation History Records
// ============================================================================

struct TabRecord {
    tab_id: []u8,
    title: []u8,
    history: std.ArrayListUnmanaged([]u8),
    history_index: usize,
    refs: std.ArrayListUnmanaged(ElementRefEntry),
    last_compact_prompt: []u8,
    last_stats: CompactStats,
    created_at_ms: i64,
    updated_at_ms: i64,

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tab_id.len > 0) alloc.free(_.tab_id);
        if (_.title.len > 0) alloc.free(_.title);
        if (_.last_compact_prompt.len > 0) alloc.free(_.last_compact_prompt);
        let h: usize = 0;
        while (h < _.history.items.len) {
            if (_.history.items[h].len > 0) alloc.free(_.history.items[h]);
            h += 1;
        }
        _.history.deinit(alloc);
        let r: usize = 0;
        while (r < _.refs.items.len) {
            _.refs.items[r].deinit();
            r += 1;
        }
        _.refs.deinit(alloc);
        _.tab_id = &.{};
        _.title = &.{};
        _.last_compact_prompt = &.{};
    }

    fn currentUrl(): []const u8 {
        if (_.history.items.len == 0) return "";
        if (_.history_index >= _.history.items.len) {
            return _.history.items[_.history.items.len - 1];
        }
        return _.history.items[_.history_index];
    }

    fn clearRefs(*_) {
        let r: usize = 0;
        while (r < _.refs.items.len) {
            _.refs.items[r].deinit();
            r += 1;
        }
        _.refs.clearRetainingCapacity();
    }

    fn findRefIndex(ref_id: u32): usize? {
        let i: usize = 0;
        while (i < _.refs.items.len) {
            if (_.refs.items[i].ref_id == ref_id) return i;
            i += 1;
        }
        return null;
    }

    fn pushUrl(*_, alloc: std.mem.Allocator, url: []const u8, max_history: usize): void! {
        // Truncate any forward history beyond current history_index
        if (_.history.items.len > 0 && _.history_index + 1 < _.history.items.len) {
            let cut = _.history_index + 1;
            while (cut < _.history.items.len) {
                if (_.history.items[cut].len > 0) alloc.free(_.history.items[cut]);
                cut += 1;
            }
            _.history.items.len = _.history_index + 1;
        }

        // Enforce max_history ring cap by dropping oldest entry
        while (_.history.items.len >= max_history && _.history.items.len > 0) {
            if (_.history.items[0].len > 0) alloc.free(_.history.items[0]);
            * = _.history.orderedRemove(0);
            if (_.history_index > 0) _.history_index -= 1;
        }

        const owned = dupSlice(alloc, url)?;
        errdefer if (owned.len > 0) alloc.free(owned);
        _.history.append(alloc, owned) catch return BrowserKitError.OutOfMemory;
        _.history_index = _.history.items.len - 1;
    }
}

struct SessionRecord {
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

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.session_id.len > 0) alloc.free(_.session_id);
        let t: usize = 0;
        while (t < _.tabs.items.len) {
            _.tabs.items[t].deinit(alloc);
            t += 1;
        }
        _.tabs.deinit(alloc);
        let tr: usize = 0;
        while (tr < _.traces.items.len) {
            _.traces.items[tr].deinit();
            tr += 1;
        }
        _.traces.deinit(alloc);
        _.session_id = &.{};
    }

    fn findTabIndex(tab_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tabs.items.len) {
            if (std.mem.eql(u8, _.tabs.items[i].tab_id, tab_id)) return i;
            i += 1;
        }
        return null;
    }

    fn appendTrace(
        *_,
        alloc: std.mem.Allocator,
        max_traces: usize,
        tab_id: []const u8,
        kind: ActionKind,
        ref_id: u32,
        target_summary: []const u8,
        allowed: bool,
        decision: PolicyDecisionKind,
        fingerprint: u64,
        now_ms: i64,
    ): void! {
        if (max_traces == 0) return;
        while (_.traces.items.len >= max_traces && _.traces.items.len > 0) {
            _.traces.items[0].deinit();
            * = _.traces.orderedRemove(0);
        }
        const tid = dupSlice(alloc, tab_id)?;
        errdefer if (tid.len > 0) alloc.free(tid);
        const sum = dupSlice(alloc, target_summary)?;
        errdefer if (sum.len > 0) alloc.free(sum);

        _.next_trace_seq += 1;
        _.traces.append(alloc, ActionTraceEntry {
            alloc: alloc,
            seq: _.next_trace_seq,
            timestamp_ms: now_ms,
            tab_id: tid,
            kind: kind,
            ref_id: ref_id,
            target_summary: sum,
            allowed: allowed,
            decision: decision,
            fingerprint: fingerprint,
            freed: false,
        }) catch return BrowserKitError.OutOfMemory;
    }
}

struct TenantHubRecord {
    tenant_id: []u8,
    policy: TenantPolicyConfig,
    rules: std.ArrayListUnmanaged(DomainRuleRecord),
    sessions: std.ArrayListUnmanaged(SessionRecord),

    fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.tenant_id.len > 0) alloc.free(_.tenant_id);
        let r: usize = 0;
        while (r < _.rules.items.len) {
            _.rules.items[r].deinit(alloc);
            r += 1;
        }
        _.rules.deinit(alloc);
        let s: usize = 0;
        while (s < _.sessions.items.len) {
            _.sessions.items[s].deinit(alloc);
            s += 1;
        }
        _.sessions.deinit(alloc);
        _.tenant_id = &.{};
    }

    fn findSessionIndex(session_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.sessions.items.len) {
            if (std.mem.eql(u8, _.sessions.items[i].session_id, session_id)) return i;
            i += 1;
        }
        return null;
    }
}

// ============================================================================
// 5. Multi-Tenant Browser Session Hub & "BRK1" Zstd Cold Archive
// ============================================================================

struct SerializedPayload {
    raw: []u8,
    session_count: u32,
}

pub struct BrowserSessionHub {
    alloc: std.mem.Allocator,
    config: BrowserKitConfig,
    tenants: std.ArrayListUnmanaged(TenantHubRecord),
    total_actions_evaluated: u64 = 0,
    total_actions_allowed: u64 = 0,
    total_actions_denied: u64 = 0,
    total_ssrf_blocked: u64 = 0,
    total_sensitive_blocked: u64 = 0,
    total_loops_detected: u64 = 0,
    total_snapshots_compacted: u64 = 0,
    total_injections_stripped: u64 = 0,
    freed: bool = false,

    pub static fn init(alloc: std.mem.Allocator): BrowserSessionHub! {
        return BrowserSessionHub.initWithConfig(alloc, BrowserKitConfig {});
    }

    pub static fn initWithConfig(alloc: std.mem.Allocator, config: BrowserKitConfig): BrowserSessionHub! {
        config.validate()?;
        return BrowserSessionHub {
            alloc: alloc,
            config: config,
            tenants: .empty,
            freed: false,
        };
    }

    pub fn deinit(*_) {
        if (_.freed) return;
        _.freed = true;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            _.tenants.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.deinit(_.alloc);
    }

    ~init() {
        _.deinit();
    }

    fn findTenantIndex(tenant_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            if (std.mem.eql(u8, _.tenants.items[i].tenant_id, tenant_id)) return i;
            i += 1;
        }
        return null;
    }

    fn ensureTenant(*_, tenant_id: []const u8): usize! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) return idx;
        if (_.tenants.items.len >= _.config.max_tenants) {
            return BrowserKitError.TenantCapacityExceeded;
        }
        const tid = dupSlice(_.alloc, tenant_id)?;
        errdefer _.alloc.free(tid);
        _.tenants.append(_.alloc, TenantHubRecord {
            tenant_id: tid,
            policy: TenantPolicyConfig {
                max_steps_per_session: _.config.default_max_steps_per_session,
                loop_repeat_threshold: _.config.default_loop_repeat_threshold,
            },
            rules: .empty,
            sessions: .empty,
        }) catch return BrowserKitError.OutOfMemory;
        return _.tenants.items.len - 1;
    }

    // --- Policy Configuration & Validation ---

    pub fn setTenantPolicy(*_, tenant_id: []const u8, policy: TenantPolicyConfig): void! {
        const idx = _.ensureTenant(tenant_id)?;
        _.tenants.items[idx].policy = policy;
    }

    pub fn getTenantPolicy(tenant_id: []const u8): TenantPolicyConfig {
        if (idx := _.findTenantIndex(tenant_id)) {
            return _.tenants.items[idx].policy;
        }
        return TenantPolicyConfig {
            max_steps_per_session: _.config.default_max_steps_per_session,
            loop_repeat_threshold: _.config.default_loop_repeat_threshold,
        };
    }

    pub fn addDomainRule(*_, tenant_id: []const u8, kind: DomainRuleKind, pattern: []const u8): void! {
        const p = trimAscii(pattern);
        if (p.len == 0) return BrowserKitError.EmptyPattern;
        const idx = _.ensureTenant(tenant_id)?;
        if (_.tenants.items[idx].rules.items.len >= _.config.max_rules_per_tenant) {
            return BrowserKitError.RuleCapacityExceeded;
        }
        const pat = dupSlice(_.alloc, p)?;
        errdefer _.alloc.free(pat);
        _.tenants.items[idx].rules.append(_.alloc, DomainRuleRecord {
            kind: kind,
            pattern: pat,
        }) catch return BrowserKitError.OutOfMemory;
    }

    pub fn clearDomainRules(*_, tenant_id: []const u8): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        const idx = _.findTenantIndex(tenant_id) orelse return;
        let i: usize = 0;
        while (i < _.tenants.items[idx].rules.items.len) {
            _.tenants.items[idx].rules.items[i].deinit(_.alloc);
            i += 1;
        }
        _.tenants.items[idx].rules.clearRetainingCapacity();
    }

    pub fn validateNavigationUrl(out_alloc: std.mem.Allocator, tenant_id: []const u8, raw_url: []const u8): PolicyVerdict! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (idx := _.findTenantIndex(tenant_id)) {
            return evaluateUrlAgainstRules(out_alloc, raw_url, _.tenants.items[idx].policy, _.tenants.items[idx].rules.items);
        }
        const default_pol = TenantPolicyConfig {
            max_steps_per_session: _.config.default_max_steps_per_session,
            loop_repeat_threshold: _.config.default_loop_repeat_threshold,
        };
        const empty_rules: std.ArrayListUnmanaged(DomainRuleRecord) = .empty;
        return evaluateUrlAgainstRules(out_alloc, raw_url, default_pol, empty_rules.items);
    }

    fn enforceUrlPolicy(*_, tenant_idx: usize, raw_url: []const u8): void! {
        let v = evaluateUrlAgainstRules(_.alloc, raw_url, _.tenants.items[tenant_idx].policy, _.tenants.items[tenant_idx].rules.items)?;
        defer v.deinit();
        if (!v.allowed) {
            if (v.decision == .DenySsrf) {
                _.total_ssrf_blocked += 1;
                return BrowserKitError.SsrfBlocked;
            }
            if (v.decision == .DenyScheme) return BrowserKitError.UnsupportedScheme;
            if (v.decision == .DenyDomainBlocklist) return BrowserKitError.DomainDenied;
            if (v.decision == .DenyDomainNotAllowlisted) return BrowserKitError.DomainNotAllowed;
            return BrowserKitError.InvalidUrl;
        }
    }

    // --- Session & Multi-Tab Lifecycle ---

    pub fn createSession(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        initial_url: []const u8,
        now_ms: i64,
    ): void! {
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.ensureTenant(tenant_id)?;
        if (_.tenants.items[tidx].findSessionIndex(session_id) != null) {
            return BrowserKitError.SessionAlreadyExists;
        }
        if (_.tenants.items[tidx].sessions.items.len >= _.config.max_sessions_per_tenant) {
            return BrowserKitError.SessionCapacityExceeded;
        }

        if (initial_url.len > 0) {
            _.enforceUrlPolicy(tidx, initial_url)?;
        }

        const sid = dupSlice(_.alloc, session_id)?;
        errdefer _.alloc.free(sid);

        const default_tab_id = dupSlice(_.alloc, "tab-1")?;
        errdefer _.alloc.free(default_tab_id);

        let tab = TabRecord {
            tab_id: default_tab_id,
            title: &.{},
            history: .empty,
            history_index: 0,
            refs: .empty,
            last_compact_prompt: &.{},
            last_stats: CompactStats {},
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
        };
        errdefer tab.deinit(_.alloc);

        if (initial_url.len > 0) {
            tab.pushUrl(_.alloc, initial_url, _.config.max_history_per_tab)?;
        }

        let tabs: std.ArrayListUnmanaged(TabRecord) = .empty;
        errdefer {
            let t: usize = 0;
            while (t < tabs.items.len) {
                tabs.items[t].deinit(_.alloc);
                t += 1;
            }
            tabs.deinit(_.alloc);
        }
        tabs.append(_.alloc, tab) catch return BrowserKitError.OutOfMemory;

        _.tenants.items[tidx].sessions.append(_.alloc, SessionRecord {
            session_id: sid,
            tabs: tabs,
            active_tab_index: 0,
            step_count: 0,
            last_action_fingerprint: 0,
            consecutive_repeats: 0,
            next_trace_seq: 0,
            traces: .empty,
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
        }) catch return BrowserKitError.OutOfMemory;
    }

    pub fn closeSession(*_, tenant_id: []const u8, session_id: []const u8): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        _.tenants.items[tidx].sessions.items[sidx].deinit(_.alloc);
        * = _.tenants.items[tidx].sessions.orderedRemove(sidx);
    }

    pub fn hasSession(tenant_id: []const u8, session_id: []const u8): bool {
        const tidx = _.findTenantIndex(tenant_id) orelse return false;
        return _.tenants.items[tidx].findSessionIndex(session_id) != null;
    }

    pub fn tenantCount(): usize {
        return _.tenants.items.len;
    }

    pub fn sessionCount(): usize {
        let total: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total += _.tenants.items[i].sessions.items.len;
            i += 1;
        }
        return total;
    }

    pub fn openTab(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        tab_id: []const u8,
        initial_url: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        if (tab_id.len == 0) return BrowserKitError.EmptyTabId;

        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;

        if (_.tenants.items[tidx].sessions.items[sidx].findTabIndex(tab_id) != null) {
            return BrowserKitError.TabAlreadyExists;
        }
        if (_.tenants.items[tidx].sessions.items[sidx].tabs.items.len >= _.config.max_tabs_per_session) {
            return BrowserKitError.TabCapacityExceeded;
        }

        if (initial_url.len > 0) {
            _.enforceUrlPolicy(tidx, initial_url)?;
        }

        const owned_tid = dupSlice(_.alloc, tab_id)?;
        errdefer _.alloc.free(owned_tid);

        let tab = TabRecord {
            tab_id: owned_tid,
            title: &.{},
            history: .empty,
            history_index: 0,
            refs: .empty,
            last_compact_prompt: &.{},
            last_stats: CompactStats {},
            created_at_ms: now_ms,
            updated_at_ms: now_ms,
        };
        errdefer tab.deinit(_.alloc);

        if (initial_url.len > 0) {
            tab.pushUrl(_.alloc, initial_url, _.config.max_history_per_tab)?;
        }

        _.tenants.items[tidx].sessions.items[sidx].tabs.append(_.alloc, tab) catch return BrowserKitError.OutOfMemory;
        const new_idx = _.tenants.items[tidx].sessions.items[sidx].tabs.items.len - 1;
        _.tenants.items[tidx].sessions.items[sidx].active_tab_index = new_idx;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;
    }

    pub fn switchTab(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        tab_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        if (tab_id.len == 0) return BrowserKitError.EmptyTabId;

        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const tab_idx = _.tenants.items[tidx].sessions.items[sidx].findTabIndex(tab_id) orelse return BrowserKitError.TabNotFound;

        _.tenants.items[tidx].sessions.items[sidx].active_tab_index = tab_idx;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;
    }

    pub fn closeTab(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        tab_id: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        if (tab_id.len == 0) return BrowserKitError.EmptyTabId;

        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        if (_.tenants.items[tidx].sessions.items[sidx].tabs.items.len <= 1) {
            return BrowserKitError.CannotCloseLastTab;
        }
        const tab_idx = _.tenants.items[tidx].sessions.items[sidx].findTabIndex(tab_id) orelse return BrowserKitError.TabNotFound;

        _.tenants.items[tidx].sessions.items[sidx].tabs.items[tab_idx].deinit(_.alloc);
        * = _.tenants.items[tidx].sessions.items[sidx].tabs.orderedRemove(tab_idx);

        const remaining = _.tenants.items[tidx].sessions.items[sidx].tabs.items.len;
        if (_.tenants.items[tidx].sessions.items[sidx].active_tab_index >= remaining) {
            _.tenants.items[tidx].sessions.items[sidx].active_tab_index = remaining - 1;
        }
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;
    }

    // --- Navigation & History (navigate / goBack / goForward) ---

    pub fn navigate(
        *_,
        tenant_id: []const u8,
        session_id: []const u8,
        url: []const u8,
        title: []const u8,
        now_ms: i64,
    ): void! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        if (url.len == 0) return BrowserKitError.EmptyUrl;

        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;

        const pol = _.tenants.items[tidx].policy;
        if (_.tenants.items[tidx].sessions.items[sidx].step_count >= pol.max_steps_per_session) {
            _.total_actions_evaluated += 1;
            _.total_actions_denied += 1;
            return BrowserKitError.ActionBudgetExceeded;
        }

        const fp = computeActionFingerprint(.Navigate, 0, url, "", "");
        const prev_fp = _.tenants.items[tidx].sessions.items[sidx].last_action_fingerprint;
        const next_rep = if (prev_fp == fp && prev_fp != 0)
            _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats + 1
        else
            1;
        if (next_rep >= pol.loop_repeat_threshold) {
            _.total_actions_evaluated += 1;
            _.total_actions_denied += 1;
            _.total_loops_detected += 1;
            return BrowserKitError.ActionLoopDetected;
        }

        _.total_actions_evaluated += 1;
        _.enforceUrlPolicy(tidx, url) catch |e| {
            _.total_actions_denied += 1;
            return e;
        };

        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].pushUrl(_.alloc, url, _.config.max_history_per_tab)?;
        if (_.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].title.len > 0) {
            _.alloc.free(_.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].title);
            _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].title = &.{};
        }
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].title = dupSlice(_.alloc, title)?;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].updated_at_ms = now_ms;

        _.tenants.items[tidx].sessions.items[sidx].step_count += 1;
        _.tenants.items[tidx].sessions.items[sidx].last_action_fingerprint = fp;
        _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats = next_rep;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;

        const tab_id_ref = _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].tab_id;
        _.tenants.items[tidx].sessions.items[sidx].appendTrace(
            _.alloc,
            _.config.max_trace_entries,
            tab_id_ref,
            .Navigate,
            0,
            url,
            true,
            .Allow,
            fp,
            now_ms,
        )?;
        _.total_actions_allowed += 1;
    }

    pub fn goBack(*_, tenant_id: []const u8, session_id: []const u8, now_ms: i64): []const u8! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;

        if (_.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history.items.len == 0 ||
            _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history_index == 0)
        {
            return BrowserKitError.HistoryBoundaryReached;
        }
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history_index -= 1;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].updated_at_ms = now_ms;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;
        return _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].currentUrl();
    }

    pub fn goForward(*_, tenant_id: []const u8, session_id: []const u8, now_ms: i64): []const u8! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;

        const hlen = _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history.items.len;
        if (hlen == 0 || _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history_index + 1 >= hlen) {
            return BrowserKitError.HistoryBoundaryReached;
        }
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].history_index += 1;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].updated_at_ms = now_ms;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;
        return _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].currentUrl();
    }

    pub fn currentUrl(tenant_id: []const u8, session_id: []const u8): []const u8! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;
        return _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].currentUrl();
    }

    // --- DOM/AX Snapshot Ingestion & Element Ref Lookup ---

    pub fn ingestDomSnapshot(
        *_,
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        nodes: []const DomNodeInput,
        opts: CompactOptions,
        now_ms: i64,
    ): CompactTreeResult! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;

        const force_strip = _.tenants.items[tidx].policy.strip_prompt_injections;
        const effective_opts = CompactOptions {
            max_nodes: opts.max_nodes,
            max_text_len: opts.max_text_len,
            include_headings: opts.include_headings,
            include_landmarks: opts.include_landmarks,
            include_urls: opts.include_urls,
            strip_hidden_nodes: if (force_strip) true else opts.strip_hidden_nodes,
            strip_prompt_directives: if (force_strip) true else opts.strip_prompt_directives,
            preserve_disabled: opts.preserve_disabled,
        };

        let res = compactAccessibilityTree(out_alloc, nodes, effective_opts)?;
        errdefer res.deinit();

        // Bind cloned element refs & prompt snapshot to active tab
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].clearRefs();
        let i: usize = 0;
        while (i < res.refs.len) {
            let cloned = res.refs[i].clone(_.alloc)?;
            _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].refs.append(_.alloc, cloned) catch {
                cloned.deinit();
                return BrowserKitError.OutOfMemory;
            };
            // Ownership transferred into tab.refs; disarm local RAII destructor
            cloned.freed = true;
            i += 1;
        }

        if (_.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].last_compact_prompt.len > 0) {
            _.alloc.free(_.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].last_compact_prompt);
            _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].last_compact_prompt = &.{};
        }
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].last_compact_prompt = dupSlice(_.alloc, res.prompt_text)?;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].last_stats = res.stats;
        _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].updated_at_ms = now_ms;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = now_ms;

        _.total_snapshots_compacted += 1;
        _.total_injections_stripped += @as(u64, res.stats.stripped_injection_count);
        return res;
    }

    pub fn resolveElementRef(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        ref_id: u32,
    ): ElementRefEntry! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;
        const ridx = _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].findRefIndex(ref_id) orelse {
            return BrowserKitError.ElementRefNotFound;
        };
        return _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].refs.items[ridx].clone(out_alloc);
    }

    // --- Guarded Action Evaluation, Loop Detection & Execution Trace ---

    pub fn executeAction(*_, out_alloc: std.mem.Allocator, req: ActionRequest): PolicyVerdict! {
        if (req.tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (req.session_id.len == 0) return BrowserKitError.EmptySessionId;

        const tidx = _.findTenantIndex(req.tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(req.session_id) orelse return BrowserKitError.SessionNotFound;

        let tab_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;
        if (req.tab_id.len > 0) {
            tab_idx = _.tenants.items[tidx].sessions.items[sidx].findTabIndex(req.tab_id) orelse return BrowserKitError.TabNotFound;
        }

        const pol = _.tenants.items[tidx].policy;
        const cur_steps = _.tenants.items[tidx].sessions.items[sidx].step_count;
        const fp = computeActionFingerprint(req.kind, req.ref_id, req.url, req.text_value, req.selector);
        const prev_fp = _.tenants.items[tidx].sessions.items[sidx].last_action_fingerprint;
        const next_rep = if (prev_fp == fp && prev_fp != 0)
            _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats + 1
        else
            1;

        _.total_actions_evaluated += 1;

        // Resolve target ref index if ref_id != 0 (never copy owning ElementRefEntry by value)
        let target_ref_idx: usize? = null;
        if (req.ref_id != 0) {
            const ridx_opt = _.tenants.items[tidx].sessions.items[sidx].tabs.items[tab_idx].findRefIndex(req.ref_id);
            if (ridx := ridx_opt) {
                target_ref_idx = ridx;
            } else {
                _.total_actions_denied += 1;
                return BrowserKitError.ElementRefNotFound;
            }
        }

        const tab_id_ref = _.tenants.items[tidx].sessions.items[sidx].tabs.items[tab_idx].tab_id;
        const summary = if (req.url.len > 0)
            req.url
        else if (req.selector.len > 0)
            req.selector
        else
            req.kind.asStr();

        // 1. Step budget check
        if (cur_steps >= pol.max_steps_per_session) {
            _.total_actions_denied += 1;
            _.tenants.items[tidx].sessions.items[sidx].appendTrace(
                _.alloc,
                _.config.max_trace_entries,
                tab_id_ref,
                req.kind,
                req.ref_id,
                summary,
                false,
                .DenyBudgetExceeded,
                fp,
                req.now_ms,
            )?;
            return BrowserKitError.ActionBudgetExceeded;
        }

        // 2. Anti-infinite-loop check
        if (next_rep >= pol.loop_repeat_threshold) {
            _.total_actions_denied += 1;
            _.total_loops_detected += 1;
            _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats = next_rep;
            _.tenants.items[tidx].sessions.items[sidx].appendTrace(
                _.alloc,
                _.config.max_trace_entries,
                tab_id_ref,
                req.kind,
                req.ref_id,
                summary,
                false,
                .DenyActionLoop,
                fp,
                req.now_ms,
            )?;
            return BrowserKitError.ActionLoopDetected;
        }

        // 3. URL navigation SSRF & scheme check
        if ((req.kind == .Navigate || req.kind == .OpenTab) && req.url.len > 0) {
            let v = evaluateUrlAgainstRules(out_alloc, req.url, pol, _.tenants.items[tidx].rules.items)?;
            if (!v.allowed) {
                _.total_actions_denied += 1;
                if (v.decision == .DenySsrf) _.total_ssrf_blocked += 1;
                _.tenants.items[tidx].sessions.items[sidx].appendTrace(
                    _.alloc,
                    _.config.max_trace_entries,
                    tab_id_ref,
                    req.kind,
                    req.ref_id,
                    req.url,
                    false,
                    v.decision,
                    fp,
                    req.now_ms,
                )?;
                return v;
            }
            v.deinit();
        }

        // 4. Sensitive form field protection
        if (req.kind == .TypeText || req.kind == .Submit) {
            let sens = false;
            if (ridx := target_ref_idx) {
                const r_ptr = &_.tenants.items[tidx].sessions.items[sidx].tabs.items[tab_idx].refs.items[ridx];
                if (r_ptr.sensitive || isSensitiveField(r_ptr.input_kind, r_ptr.name_attr, "", r_ptr.label, r_ptr.placeholder)) {
                    sens = true;
                }
            }
            if (!sens && req.selector.len > 0) {
                if (isSensitiveField(.None, req.selector, req.selector, "", "")) {
                    sens = true;
                }
            }
            if (sens && !pol.allow_sensitive_fill && !req.authorized_sensitive) {
                _.total_actions_denied += 1;
                _.total_sensitive_blocked += 1;
                _.tenants.items[tidx].sessions.items[sidx].appendTrace(
                    _.alloc,
                    _.config.max_trace_entries,
                    tab_id_ref,
                    req.kind,
                    req.ref_id,
                    summary,
                    false,
                    .DenySensitiveField,
                    fp,
                    req.now_ms,
                )?;
                return makeVerdict(
                    out_alloc,
                    false,
                    .DenySensitiveField,
                    "Blocked unauthorized fill/submit on sensitive credential or payment field",
                    "sensitive_field_guard",
                    true,
                );
            }
        }

        // 5. Link click URL validation
        if (req.kind == .Click) {
            if (ridx := target_ref_idx) {
                const r_ptr = &_.tenants.items[tidx].sessions.items[sidx].tabs.items[tab_idx].refs.items[ridx];
                if (r_ptr.role == .Link && r_ptr.href.len > 0) {
                    let v = evaluateUrlAgainstRules(out_alloc, r_ptr.href, pol, _.tenants.items[tidx].rules.items)?;
                    if (!v.allowed) {
                        _.total_actions_denied += 1;
                        if (v.decision == .DenySsrf) _.total_ssrf_blocked += 1;
                        _.tenants.items[tidx].sessions.items[sidx].appendTrace(
                            _.alloc,
                            _.config.max_trace_entries,
                            tab_id_ref,
                            req.kind,
                            req.ref_id,
                            r_ptr.href,
                            false,
                            v.decision,
                            fp,
                            req.now_ms,
                        )?;
                        return v;
                    }
                    v.deinit();
                }
            }
        }

        // Allowed: advance session state & record trace
        _.tenants.items[tidx].sessions.items[sidx].step_count += 1;
        _.tenants.items[tidx].sessions.items[sidx].last_action_fingerprint = fp;
        _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats = next_rep;
        _.tenants.items[tidx].sessions.items[sidx].updated_at_ms = req.now_ms;
        _.tenants.items[tidx].sessions.items[sidx].appendTrace(
            _.alloc,
            _.config.max_trace_entries,
            tab_id_ref,
            req.kind,
            req.ref_id,
            summary,
            true,
            .Allow,
            fp,
            req.now_ms,
        )?;
        _.total_actions_allowed += 1;

        return makeVerdict(out_alloc, true, .Allow, "Action validated and recorded", "", false);
    }

    pub fn validateActionPlan(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
        actions: []const ActionRequest,
    ): PlanValidationResult! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;

        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const active_idx = _.tenants.items[tidx].sessions.items[sidx].active_tab_index;
        const pol = _.tenants.items[tidx].policy;
        const rules = _.tenants.items[tidx].rules.items;
        const refs = _.tenants.items[tidx].sessions.items[sidx].tabs.items[active_idx].refs.items;

        let allowed_count: u32 = 0;
        let denied_count: u32 = 0;
        let first_denied_idx: u32 = 0;
        let has_denied = false;
        let first_decision = PolicyDecisionKind.Allow;
        let first_reason: []u8 = dupSlice(out_alloc, "")?;
        errdefer if (first_reason.len > 0) out_alloc.free(first_reason);

        let sim_steps = _.tenants.items[tidx].sessions.items[sidx].step_count;
        let last_fp = _.tenants.items[tidx].sessions.items[sidx].last_action_fingerprint;
        let repeats = _.tenants.items[tidx].sessions.items[sidx].consecutive_repeats;

        let i: usize = 0;
        while (i < actions.len) {
            const act = actions[i];
            const fp = computeActionFingerprint(act.kind, act.ref_id, act.url, act.text_value, act.selector);
            if (last_fp == fp && last_fp != 0) {
                repeats += 1;
            } else {
                last_fp = fp;
                repeats = 1;
            }

            let step_ok = true;
            let step_dec = PolicyDecisionKind.Allow;
            let reason_str: []const u8 = "ok";

            if (sim_steps >= pol.max_steps_per_session) {
                step_ok = false;
                step_dec = .DenyBudgetExceeded;
                reason_str = "Action plan exceeds session step budget";
            } else if (repeats >= pol.loop_repeat_threshold) {
                step_ok = false;
                step_dec = .DenyActionLoop;
                reason_str = "Action plan triggers consecutive duplicate action loop guard";
            } else if ((act.kind == .Navigate || act.kind == .OpenTab) && act.url.len > 0) {
                let v = evaluateUrlAgainstRules(out_alloc, act.url, pol, rules)?;
                defer v.deinit();
                if (!v.allowed) {
                    step_ok = false;
                    step_dec = v.decision;
                    if (!has_denied) {
                        first_reason = dupSlice(out_alloc, v.reason)?;
                    }
                }
            } else if (act.kind == .TypeText || act.kind == .Submit) {
                let sens = false;
                if (act.ref_id != 0) {
                    let r: usize = 0;
                    while (r < refs.len) {
                        if (refs[r].ref_id == act.ref_id) {
                            if (refs[r].sensitive || isSensitiveField(refs[r].input_kind, refs[r].name_attr, "", refs[r].label, refs[r].placeholder)) {
                                sens = true;
                            }
                            break;
                        }
                        r += 1;
                    }
                }
                if (!sens && act.selector.len > 0) {
                    if (isSensitiveField(.None, act.selector, act.selector, "", "")) sens = true;
                }
                if (sens && !pol.allow_sensitive_fill && !act.authorized_sensitive) {
                    step_ok = false;
                    step_dec = .DenySensitiveField;
                    reason_str = "Action plan attempts unauthorized fill on sensitive field";
                }
            }

            if (step_ok) {
                allowed_count += 1;
                sim_steps += 1;
            } else {
                denied_count += 1;
                if (!has_denied) {
                    has_denied = true;
                    first_denied_idx = @intCast(i);
                    first_decision = step_dec;
                    if (first_reason.len == 0) {
                        first_reason = dupSlice(out_alloc, reason_str)?;
                    }
                }
            }
            i += 1;
        }

        return PlanValidationResult {
            alloc: out_alloc,
            all_allowed: !has_denied,
            total_actions: @intCast(actions.len),
            allowed_count: allowed_count,
            denied_count: denied_count,
            first_denied_index: first_denied_idx,
            first_decision: first_decision,
            first_reason: first_reason,
            freed: false,
        };
    }

    // --- Inspection, Metrics & Markdown Operational Report ---

    pub fn getSessionSnapshot(
        out_alloc: std.mem.Allocator,
        tenant_id: []const u8,
        session_id: []const u8,
    ): SessionSnapshot! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        if (session_id.len == 0) return BrowserKitError.EmptySessionId;
        const tidx = _.findTenantIndex(tenant_id) orelse return BrowserKitError.TenantNotFound;
        const sidx = _.tenants.items[tidx].findSessionIndex(session_id) orelse return BrowserKitError.SessionNotFound;
        const sess = _.tenants.items[tidx].sessions.items[sidx];
        const tab = sess.tabs.items[sess.active_tab_index];

        const tid_c = dupSlice(out_alloc, tenant_id)?;
        errdefer if (tid_c.len > 0) out_alloc.free(tid_c);
        const sid_c = dupSlice(out_alloc, sess.session_id)?;
        errdefer if (sid_c.len > 0) out_alloc.free(sid_c);
        const tab_id_c = dupSlice(out_alloc, tab.tab_id)?;
        errdefer if (tab_id_c.len > 0) out_alloc.free(tab_id_c);
        const url_c = dupSlice(out_alloc, tab.currentUrl())?;
        errdefer if (url_c.len > 0) out_alloc.free(url_c);
        const title_c = dupSlice(out_alloc, tab.title)?;
        errdefer if (title_c.len > 0) out_alloc.free(title_c);

        return SessionSnapshot {
            alloc: out_alloc,
            tenant_id: tid_c,
            session_id: sid_c,
            active_tab_id: tab_id_c,
            active_url: url_c,
            active_title: title_c,
            tab_count: @intCast(sess.tabs.items.len),
            history_len: @intCast(tab.history.items.len),
            history_index: @intCast(tab.history_index),
            step_count: sess.step_count,
            max_steps: _.tenants.items[tidx].policy.max_steps_per_session,
            consecutive_repeats: sess.consecutive_repeats,
            trace_count: @intCast(sess.traces.items.len),
            active_ref_count: @intCast(tab.refs.items.len),
            created_at_ms: sess.created_at_ms,
            updated_at_ms: sess.updated_at_ms,
            freed: false,
        };
    }

    pub fn getMetrics(): HubMetrics {
        let total_sessions: usize = 0;
        let total_tabs: usize = 0;
        let i: usize = 0;
        while (i < _.tenants.items.len) {
            total_sessions += _.tenants.items[i].sessions.items.len;
            let s: usize = 0;
            while (s < _.tenants.items[i].sessions.items.len) {
                total_tabs += _.tenants.items[i].sessions.items[s].tabs.items.len;
                s += 1;
            }
            i += 1;
        }
        return HubMetrics {
            tenant_count: _.tenants.items.len,
            session_count: total_sessions,
            tab_count: total_tabs,
            total_actions_evaluated: _.total_actions_evaluated,
            total_actions_allowed: _.total_actions_allowed,
            total_actions_denied: _.total_actions_denied,
            total_ssrf_blocked: _.total_ssrf_blocked,
            total_sensitive_blocked: _.total_sensitive_blocked,
            total_loops_detected: _.total_loops_detected,
            total_snapshots_compacted: _.total_snapshots_compacted,
            total_injections_stripped: _.total_injections_stripped,
        };
    }

    pub fn renderMarkdownReport(out_alloc: std.mem.Allocator): []u8! {
        const m = _.getMetrics();
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        const header = std.fmt.allocPrint(
            out_alloc,
            "# @cap/agent-browser-kit Operational Report\n\n" ++
                "- Tenants: {d}\n" ++
                "- Active Sessions: {d}\n" ++
                "- Open Tabs: {d}\n" ++
                "- Actions Evaluated: {d} (allowed: {d}, denied: {d})\n" ++
                "- SSRF Blocked: {d} | Sensitive Fields Blocked: {d} | Loops Detected: {d}\n" ++
                "- DOM Snapshots Compacted: {d} | Hidden Directives Stripped: {d}\n",
            .{
                m.tenant_count,
                m.session_count,
                m.tab_count,
                m.total_actions_evaluated,
                m.total_actions_allowed,
                m.total_actions_denied,
                m.total_ssrf_blocked,
                m.total_sensitive_blocked,
                m.total_loops_detected,
                m.total_snapshots_compacted,
                m.total_injections_stripped,
            },
        ) catch return BrowserKitError.OutOfMemory;
        defer out_alloc.free(header);
        buf.appendSlice(out_alloc, header) catch return BrowserKitError.OutOfMemory;

        return buf.toOwnedSlice(out_alloc) catch return BrowserKitError.OutOfMemory;
    }

    // --- RFC 8878 Zstd ("BRK1") Cold Archive & Lossless Restore ---

    fn serializeHubPayload(out_alloc: std.mem.Allocator, tenant_filter: []const u8): SerializedPayload! {
        let buf: std.ArrayListUnmanaged(u8) = .empty;
        errdefer buf.deinit(out_alloc);

        // Count matching tenants
        let match_tenants: u32 = 0;
        let ti: usize = 0;
        while (ti < _.tenants.items.len) {
            if (tenant_filter.len == 0 || std.mem.eql(u8, _.tenants.items[ti].tenant_id, tenant_filter)) {
                match_tenants += 1;
            }
            ti += 1;
        }
        if (tenant_filter.len > 0 && match_tenants == 0) {
            return BrowserKitError.TenantNotFound;
        }

        // Write hub-level telemetry + tenant count
        appendU64Le(&buf, out_alloc, _.total_actions_evaluated)?;
        appendU64Le(&buf, out_alloc, _.total_actions_allowed)?;
        appendU64Le(&buf, out_alloc, _.total_actions_denied)?;
        appendU64Le(&buf, out_alloc, _.total_ssrf_blocked)?;
        appendU64Le(&buf, out_alloc, _.total_sensitive_blocked)?;
        appendU64Le(&buf, out_alloc, _.total_loops_detected)?;
        appendU64Le(&buf, out_alloc, _.total_snapshots_compacted)?;
        appendU64Le(&buf, out_alloc, _.total_injections_stripped)?;
        appendU32Le(&buf, out_alloc, match_tenants)?;

        let total_sessions: u32 = 0;
        let t_idx: usize = 0;
        while (t_idx < _.tenants.items.len) {
            const tenant = _.tenants.items[t_idx];
            if (tenant_filter.len > 0 && !std.mem.eql(u8, tenant.tenant_id, tenant_filter)) {
                t_idx += 1;
                continue;
            }

            appendLenPrefixed(&buf, out_alloc, tenant.tenant_id)?;

            // Policy bitmask + thresholds
            let pol_flags: u8 = 0;
            if (tenant.policy.allow_http) pol_flags |= 1;
            if (tenant.policy.allow_https) pol_flags |= 2;
            if (tenant.policy.allow_private_network) pol_flags |= 4;
            if (tenant.policy.allow_sensitive_fill) pol_flags |= 8;
            if (tenant.policy.require_allowlist) pol_flags |= 16;
            if (tenant.policy.strip_prompt_injections) pol_flags |= 32;
            appendU8(&buf, out_alloc, pol_flags)?;
            appendU32Le(&buf, out_alloc, tenant.policy.max_steps_per_session)?;
            appendU32Le(&buf, out_alloc, tenant.policy.loop_repeat_threshold)?;

            // Domain rules
            appendU32Le(&buf, out_alloc, @intCast(tenant.rules.items.len))?;
            let r_idx: usize = 0;
            while (r_idx < tenant.rules.items.len) {
                const rule = tenant.rules.items[r_idx];
                appendU8(&buf, out_alloc, @intCast(@intFromEnum(rule.kind)))?;
                appendLenPrefixed(&buf, out_alloc, rule.pattern)?;
                r_idx += 1;
            }

            // Sessions
            appendU32Le(&buf, out_alloc, @intCast(tenant.sessions.items.len))?;
            let s_idx: usize = 0;
            while (s_idx < tenant.sessions.items.len) {
                const sess = tenant.sessions.items[s_idx];
                total_sessions += 1;

                appendLenPrefixed(&buf, out_alloc, sess.session_id)?;
                appendU32Le(&buf, out_alloc, @intCast(sess.active_tab_index))?;
                appendU32Le(&buf, out_alloc, sess.step_count)?;
                appendU64Le(&buf, out_alloc, sess.last_action_fingerprint)?;
                appendU32Le(&buf, out_alloc, sess.consecutive_repeats)?;
                appendU64Le(&buf, out_alloc, sess.next_trace_seq)?;
                appendI64Le(&buf, out_alloc, sess.created_at_ms)?;
                appendI64Le(&buf, out_alloc, sess.updated_at_ms)?;

                // Tabs
                appendU32Le(&buf, out_alloc, @intCast(sess.tabs.items.len))?;
                let tab_i: usize = 0;
                while (tab_i < sess.tabs.items.len) {
                    const tab = sess.tabs.items[tab_i];
                    appendLenPrefixed(&buf, out_alloc, tab.tab_id)?;
                    appendLenPrefixed(&buf, out_alloc, tab.title)?;
                    appendU32Le(&buf, out_alloc, @intCast(tab.history_index))?;
                    appendI64Le(&buf, out_alloc, tab.created_at_ms)?;
                    appendI64Le(&buf, out_alloc, tab.updated_at_ms)?;
                    appendLenPrefixed(&buf, out_alloc, tab.last_compact_prompt)?;

                    // History URLs
                    appendU32Le(&buf, out_alloc, @intCast(tab.history.items.len))?;
                    let hi: usize = 0;
                    while (hi < tab.history.items.len) {
                        appendLenPrefixed(&buf, out_alloc, tab.history.items[hi])?;
                        hi += 1;
                    }

                    // Element refs
                    appendU32Le(&buf, out_alloc, @intCast(tab.refs.items.len))?;
                    let ri: usize = 0;
                    while (ri < tab.refs.items.len) {
                        const er = tab.refs.items[ri];
                        appendU32Le(&buf, out_alloc, er.ref_id)?;
                        appendU32Le(&buf, out_alloc, er.node_id)?;
                        appendU8(&buf, out_alloc, @intCast(@intFromEnum(er.role)))?;
                        appendU8(&buf, out_alloc, @intCast(@intFromEnum(er.input_kind)))?;
                        let eflags: u8 = 0;
                        if (er.sensitive) eflags |= 1;
                        if (er.disabled) eflags |= 2;
                        appendU8(&buf, out_alloc, eflags)?;
                        appendLenPrefixed(&buf, out_alloc, er.tag)?;
                        appendLenPrefixed(&buf, out_alloc, er.label)?;
                        appendLenPrefixed(&buf, out_alloc, er.placeholder)?;
                        appendLenPrefixed(&buf, out_alloc, er.href)?;
                        appendLenPrefixed(&buf, out_alloc, er.css_selector)?;
                        appendLenPrefixed(&buf, out_alloc, er.name_attr)?;
                        ri += 1;
                    }
                    tab_i += 1;
                }

                // Action traces
                appendU32Le(&buf, out_alloc, @intCast(sess.traces.items.len))?;
                let tr_i: usize = 0;
                while (tr_i < sess.traces.items.len) {
                    const tr = sess.traces.items[tr_i];
                    appendU64Le(&buf, out_alloc, tr.seq)?;
                    appendI64Le(&buf, out_alloc, tr.timestamp_ms)?;
                    appendLenPrefixed(&buf, out_alloc, tr.tab_id)?;
                    appendU8(&buf, out_alloc, @intCast(@intFromEnum(tr.kind)))?;
                    appendU32Le(&buf, out_alloc, tr.ref_id)?;
                    appendLenPrefixed(&buf, out_alloc, tr.target_summary)?;
                    appendU8(&buf, out_alloc, if (tr.allowed) 1 else 0)?;
                    appendU8(&buf, out_alloc, @intCast(@intFromEnum(tr.decision)))?;
                    appendU64Le(&buf, out_alloc, tr.fingerprint)?;
                    tr_i += 1;
                }

                s_idx += 1;
            }
            t_idx += 1;
        }

        const owned = buf.toOwnedSlice(out_alloc) catch return BrowserKitError.OutOfMemory;
        return SerializedPayload {
            raw: owned,
            session_count: total_sessions,
        };
    }

    fn buildArchiveFrame(out_alloc: std.mem.Allocator, tenant_filter: []const u8): []u8! {
        const ser = _.serializeHubPayload(_.alloc, tenant_filter)?;
        defer if (ser.raw.len > 0) _.alloc.free(ser.raw);

        if (ser.raw.len > _.config.max_archive_bytes) {
            return BrowserKitError.ArchiveTooLarge;
        }

        const raw_checksum = computeFnv1a64(ser.raw);
        const comp = zstdCompressWithLevel(_.alloc, ser.raw, _.config.zstd_level, true) catch {
            return BrowserKitError.CompressionFailed;
        };
        defer if (comp.len > 0) _.alloc.free(comp);

        const total_len = BRK_HEADER_SIZE + comp.len;
        if (total_len > _.config.max_archive_bytes) {
            return BrowserKitError.ArchiveTooLarge;
        }

        let frame = out_alloc.alloc(u8, total_len) catch return BrowserKitError.OutOfMemory;
        @memset(frame[0..BRK_HEADER_SIZE], 0);
        @memcpy(frame[0..4], BRK_MAGIC);
        frame[4] = BRK_VERSION;
        frame[5] = BRK_FLAG_ZSTD;
        writeU32LeAt(frame, 8, @intCast(ser.raw.len));
        writeU32LeAt(frame, 12, @intCast(comp.len));
        writeU64LeAt(frame, 16, raw_checksum);
        writeU64LeAt(frame, 24, 0);
        writeU32LeAt(frame, 32, ser.session_count);
        if (comp.len > 0) {
            @memcpy(frame[BRK_HEADER_SIZE..], comp);
        }

        const frame_checksum = computeFnv1a64(frame);
        writeU64LeAt(frame, 24, frame_checksum);
        return frame;
    }

    pub fn exportArchive(out_alloc: std.mem.Allocator): []u8! {
        return _.buildArchiveFrame(out_alloc, "");
    }

    pub fn exportTenantArchive(out_alloc: std.mem.Allocator, tenant_id: []const u8): []u8! {
        if (tenant_id.len == 0) return BrowserKitError.EmptyTenantId;
        return _.buildArchiveFrame(out_alloc, tenant_id);
    }

    pub fn importArchive(*_, archive: []const u8): ArchiveImportReport! {
        if (archive.len < BRK_HEADER_SIZE) {
            return BrowserKitError.ArchiveTooSmall;
        }
        if (archive.len > _.config.max_archive_bytes) {
            return BrowserKitError.ArchiveTooLarge;
        }

        const hdr = inspectArchiveHeader(archive)?;
        const comp_len: usize = @intCast(hdr.compressed_len);
        if (BRK_HEADER_SIZE + comp_len != archive.len) {
            return BrowserKitError.CorruptedArchive;
        }

        // Verify whole-frame FNV-1a64 checksum (with slot [24..32] zeroed)
        const verify_buf = _.alloc.alloc(u8, archive.len) catch return BrowserKitError.OutOfMemory;
        defer _.alloc.free(verify_buf);
        @memcpy(verify_buf, archive);
        writeU64LeAt(verify_buf, 24, 0);
        const calc_frame_sum = computeFnv1a64(verify_buf);
        if (calc_frame_sum != hdr.frame_checksum) {
            return BrowserKitError.ChecksumMismatch;
        }

        const comp_slice = archive[BRK_HEADER_SIZE..];
        const raw = zstdDecompress(_.alloc, comp_slice, _.config.max_archive_bytes) catch {
            return BrowserKitError.DecompressionFailed;
        };
        defer if (raw.len > 0) _.alloc.free(raw);

        if (@as(u64, raw.len) != hdr.raw_len) {
            return BrowserKitError.CorruptedArchive;
        }
        const calc_raw_sum = computeFnv1a64(raw);
        if (calc_raw_sum != hdr.raw_checksum) {
            return BrowserKitError.ChecksumMismatch;
        }

        let cur = BinaryCursor { data: raw, pos: 0 };
        const m_eval = cur.readU64Le()?;
        const m_allow = cur.readU64Le()?;
        const m_deny = cur.readU64Le()?;
        const m_ssrf = cur.readU64Le()?;
        const m_sens = cur.readU64Le()?;
        const m_loop = cur.readU64Le()?;
        const m_snap = cur.readU64Le()?;
        const m_inj = cur.readU64Le()?;
        const tenant_count = cur.readU32Le()?;

        let report = ArchiveImportReport {
            raw_bytes: hdr.raw_len,
            compressed_bytes: hdr.compressed_len,
        };

        let ti: u32 = 0;
        while (ti < tenant_count) {
            const tenant_id = cur.readBytes()?;
            if (tenant_id.len == 0) return BrowserKitError.CorruptedArchive;

            const pol_flags = cur.readU8()?;
            const max_steps = cur.readU32Le()?;
            const loop_thresh = cur.readU32Le()?;

            const tidx = _.ensureTenant(tenant_id)?;
            _.tenants.items[tidx].policy = TenantPolicyConfig {
                allow_http: (pol_flags & 1) != 0,
                allow_https: (pol_flags & 2) != 0,
                allow_private_network: (pol_flags & 4) != 0,
                allow_sensitive_fill: (pol_flags & 8) != 0,
                require_allowlist: (pol_flags & 16) != 0,
                strip_prompt_injections: (pol_flags & 32) != 0,
                max_steps_per_session: max_steps,
                loop_repeat_threshold: loop_thresh,
            };

            // Replace domain rules for imported tenant
            _.clearDomainRules(tenant_id)?;
            const rule_count = cur.readU32Le()?;
            let ri: u32 = 0;
            while (ri < rule_count) {
                const kind = DomainRuleKind.fromU8(cur.readU8()?)?;
                const pat = cur.readBytes()?;
                _.addDomainRule(tenant_id, kind, pat)?;
                report.rules_imported += 1;
                ri += 1;
            }

            // Sessions
            const sess_count = cur.readU32Le()?;
            let si: u32 = 0;
            while (si < sess_count) {
                const sid_slice = cur.readBytes()?;
                if (sid_slice.len == 0) return BrowserKitError.CorruptedArchive;
                const active_tab_idx: usize = @intCast(cur.readU32Le()?);
                const step_count = cur.readU32Le()?;
                const last_fp = cur.readU64Le()?;
                const consec_rep = cur.readU32Le()?;
                const next_seq = cur.readU64Le()?;
                const created_ms = cur.readI64Le()?;
                const updated_ms = cur.readI64Le()?;

                const sid_owned = dupSlice(_.alloc, sid_slice)?;
                errdefer _.alloc.free(sid_owned);

                let sess = SessionRecord {
                    session_id: sid_owned,
                    tabs: .empty,
                    active_tab_index: active_tab_idx,
                    step_count: step_count,
                    last_action_fingerprint: last_fp,
                    consecutive_repeats: consec_rep,
                    next_trace_seq: next_seq,
                    traces: .empty,
                    created_at_ms: created_ms,
                    updated_at_ms: updated_ms,
                };
                errdefer sess.deinit(_.alloc);

                const tab_count = cur.readU32Le()?;
                if (tab_count == 0) return BrowserKitError.CorruptedArchive;
                let tabi: u32 = 0;
                while (tabi < tab_count) {
                    const tab_id_s = cur.readBytes()?;
                    const title_s = cur.readBytes()?;
                    const hist_idx: usize = @intCast(cur.readU32Le()?);
                    const tab_created = cur.readI64Le()?;
                    const tab_updated = cur.readI64Le()?;
                    const last_prompt_s = cur.readBytes()?;

                    const tab_id_o = dupSlice(_.alloc, tab_id_s)?;
                    errdefer if (tab_id_o.len > 0) _.alloc.free(tab_id_o);
                    const title_o = dupSlice(_.alloc, title_s)?;
                    errdefer if (title_o.len > 0) _.alloc.free(title_o);
                    const prompt_o = dupSlice(_.alloc, last_prompt_s)?;
                    errdefer if (prompt_o.len > 0) _.alloc.free(prompt_o);

                    let tab = TabRecord {
                        tab_id: tab_id_o,
                        title: title_o,
                        history: .empty,
                        history_index: hist_idx,
                        refs: .empty,
                        last_compact_prompt: prompt_o,
                        last_stats: CompactStats {},
                        created_at_ms: tab_created,
                        updated_at_ms: tab_updated,
                    };
                    errdefer tab.deinit(_.alloc);

                    const h_count = cur.readU32Le()?;
                    let hi: u32 = 0;
                    while (hi < h_count) {
                        const u_s = cur.readBytes()?;
                        const u_o = dupSlice(_.alloc, u_s)?;
                        errdefer if (u_o.len > 0) _.alloc.free(u_o);
                        tab.history.append(_.alloc, u_o) catch return BrowserKitError.OutOfMemory;
                        hi += 1;
                    }
                    if (tab.history.items.len > 0 && tab.history_index >= tab.history.items.len) {
                        tab.history_index = tab.history.items.len - 1;
                    }

                    const ref_count = cur.readU32Le()?;
                    let rfi: u32 = 0;
                    while (rfi < ref_count) {
                        const r_id = cur.readU32Le()?;
                        const n_id = cur.readU32Le()?;
                        const role = NodeRole.fromU8(cur.readU8()?)?;
                        const ikind = InputKind.fromU8(cur.readU8()?)?;
                        const eflags = cur.readU8()?;
                        const tag_s = cur.readBytes()?;
                        const label_s = cur.readBytes()?;
                        const ph_s = cur.readBytes()?;
                        const href_s = cur.readBytes()?;
                        const sel_s = cur.readBytes()?;
                        const name_s = cur.readBytes()?;

                        const tag_o = dupSlice(_.alloc, tag_s)?;
                        errdefer if (tag_o.len > 0) _.alloc.free(tag_o);
                        const label_o = dupSlice(_.alloc, label_s)?;
                        errdefer if (label_o.len > 0) _.alloc.free(label_o);
                        const ph_o = dupSlice(_.alloc, ph_s)?;
                        errdefer if (ph_o.len > 0) _.alloc.free(ph_o);
                        const href_o = dupSlice(_.alloc, href_s)?;
                        errdefer if (href_o.len > 0) _.alloc.free(href_o);
                        const sel_o = dupSlice(_.alloc, sel_s)?;
                        errdefer if (sel_o.len > 0) _.alloc.free(sel_o);
                        const name_o = dupSlice(_.alloc, name_s)?;
                        errdefer if (name_o.len > 0) _.alloc.free(name_o);

                        tab.refs.append(_.alloc, ElementRefEntry {
                            alloc: _.alloc,
                            ref_id: r_id,
                            node_id: n_id,
                            role: role,
                            input_kind: ikind,
                            sensitive: (eflags & 1) != 0,
                            disabled: (eflags & 2) != 0,
                            tag: tag_o,
                            label: label_o,
                            placeholder: ph_o,
                            href: href_o,
                            css_selector: sel_o,
                            name_attr: name_o,
                            freed: false,
                        }) catch return BrowserKitError.OutOfMemory;
                        report.refs_imported += 1;
                        rfi += 1;
                    }

                    sess.tabs.append(_.alloc, tab) catch return BrowserKitError.OutOfMemory;
                    report.tabs_imported += 1;
                    tabi += 1;
                }

                if (sess.active_tab_index >= sess.tabs.items.len) {
                    sess.active_tab_index = sess.tabs.items.len - 1;
                }

                const trace_count = cur.readU32Le()?;
                let tri: u32 = 0;
                while (tri < trace_count) {
                    const seq = cur.readU64Le()?;
                    const ts = cur.readI64Le()?;
                    const tr_tab = cur.readBytes()?;
                    const tr_kind = ActionKind.fromU8(cur.readU8()?)?;
                    const tr_ref = cur.readU32Le()?;
                    const tr_sum = cur.readBytes()?;
                    const tr_allow = cur.readU8()? != 0;
                    const tr_dec = PolicyDecisionKind.fromU8(cur.readU8()?)?;
                    const tr_fp = cur.readU64Le()?;

                    const tr_tab_o = dupSlice(_.alloc, tr_tab)?;
                    errdefer if (tr_tab_o.len > 0) _.alloc.free(tr_tab_o);
                    const tr_sum_o = dupSlice(_.alloc, tr_sum)?;
                    errdefer if (tr_sum_o.len > 0) _.alloc.free(tr_sum_o);

                    sess.traces.append(_.alloc, ActionTraceEntry {
                        alloc: _.alloc,
                        seq: seq,
                        timestamp_ms: ts,
                        tab_id: tr_tab_o,
                        kind: tr_kind,
                        ref_id: tr_ref,
                        target_summary: tr_sum_o,
                        allowed: tr_allow,
                        decision: tr_dec,
                        fingerprint: tr_fp,
                        freed: false,
                    }) catch return BrowserKitError.OutOfMemory;
                    report.traces_imported += 1;
                    tri += 1;
                }

                // Replace existing session with same ID if present
                if (existing_s := _.tenants.items[tidx].findSessionIndex(sid_slice)) {
                    _.tenants.items[tidx].sessions.items[existing_s].deinit(_.alloc);
                    _.tenants.items[tidx].sessions.items[existing_s] = sess;
                } else {
                    _.tenants.items[tidx].sessions.append(_.alloc, sess) catch return BrowserKitError.OutOfMemory;
                }
                report.sessions_imported += 1;
                si += 1;
            }
            report.tenants_imported += 1;
            ti += 1;
        }

        if (_.total_actions_evaluated == 0) {
            _.total_actions_evaluated = m_eval;
            _.total_actions_allowed = m_allow;
            _.total_actions_denied = m_deny;
            _.total_ssrf_blocked = m_ssrf;
            _.total_sensitive_blocked = m_sens;
            _.total_loops_detected = m_loop;
            _.total_snapshots_compacted = m_snap;
            _.total_injections_stripped = m_inj;
        }

        return report;
    }
}
