# `@cap/agent-browser-kit`

100% pure-CP, zero-FFI, multi-tenant **Browser-Use / Computer-Use AI Agent Kit** built for **CapSurf** headless browser and **Capdux / CapClaw** platforms, with explicit `std.mem.Allocator` and deterministic `~init()` / `deinit()` RAII (`std.heap.DebugAllocator` verified **0 bytes leaked**).

## Core Capabilities

1. **DOM / Accessibility Tree Extreme Compression & Hidden Directive Stripping (`compactAccessibilityTree`)**
   - Filters non-interactive decorative DOM wrappers and formats interactive & semantic nodes into compact LLM prompt lines (`[1] <button> "Sign In"`, `[2] <input type="email" placeholder="Work email">`).
   - Propagates visibility state down the node tree to strip `hidden`, `aria-hidden`, `display:none`, `visibility:hidden`, `opacity:0`, and `input[type="hidden"]` subtrees, eliminating hidden prompt directives while reporting exact byte/token reduction ratios (typically 80–95%).
2. **Zero-Trust Browser Action Policy Engine (`BrowserPolicyEngine` / `validateAction` / `validateActionPlan`)**
   - **URL Navigation SSRF & Scheme Guard**: Blocks `file://`, `javascript:`, `data:`, `vbscript:`, `ftp:`, cleartext `http://` (configurable), loopback/private/link-local/cloud-metadata IPv4 & IPv6 literals (`127.0.0.0/8`, `localhost`, `169.254.169.254`, `10.0.0.0/8`, `172.16.0.0/12`, `192.168.0.0/16`, `[::1]`, `[fe80::]/10`, `[fc00::]/7`, `[::ffff:169.254.169.254]`, `metadata.google.internal`), plus per-tenant wildcard domain allowlists and denylists (`*.example.com`, denylist takes precedence).
   - **Sensitive Form Field Protection**: Automatically classifies `password`, `cvv`, `ssn`, `credit-card`, `otp`, and secret fields by `InputKind` and attribute heuristics, blocking unauthorized auto-fill or submission unless explicitly authorized (`authorized_sensitive: true`).
   - **Action Budget & Anti-Infinite-Loop Guard**: Enforces per-session step caps (`ActionBudgetExceeded`), detects consecutive duplicate actions (`ActionLoopDetected`), and supports batch validation of multi-step structured action plans (`validateActionPlan`).
3. **Multi-Tenant Browser Session, Multi-Tab & Navigation History State Machine (`BrowserSessionHub`)**
   - Strict tenant namespace isolation, multi-tab lifecycle (`openTab` / `switchTab` / `closeTab`), per-tab URL history stack (`navigate` / `goBack` / `goForward`), active-tab DOM snapshot ingestion (`ingestDomSnapshot`), reverse element lookup (`resolveElementRef(ref_id)`), and full action execution trace recording.
4. **RFC 8878 Zstd (`"BRK1"`) Cold Archive & Lossless Recovery**
   - 36-byte dual FNV-1a64 self-verifying `"BRK1"` frame compressed via `cap:pack` (`zstdCompressWithLevel` / `zstdDecompress`).
   - Supports full and per-tenant export (`exportArchive` / `exportTenantArchive`), single-bit tamper detection (`ChecksumMismatch`), and lossless cross-instance cold recovery for hibernated Browser-Use Agents.

## Quick Start with CapSurf

```typescript
const std = @import("std");
import {
    BrowserSessionHub,
    TenantPolicyConfig,
    DomNodeInput,
    CompactOptions,
    ActionRequest,
} from "@cap/agent-browser-kit";

pub fn runBrowserAgent(alloc: std.mem.Allocator): void! {
    let hub = BrowserSessionHub.init(alloc)?;
    defer hub.deinit();

    // 1. Configure zero-trust tenant navigation & safety policy
    hub.setTenantPolicy("tenant_acme", TenantPolicyConfig {
        allow_http: false,
        allow_https: true,
        allow_private_network: false,
        allow_sensitive_fill: false,
        require_allowlist: true,
        max_steps_per_session: 64,
        loop_repeat_threshold: 3,
    })?;
    hub.addDomainRule("tenant_acme", .Allow, "*.acme.example.com")?;
    hub.addDomainRule("tenant_acme", .Deny, "admin.acme.example.com")?;

    // 2. Open isolated session & navigate
    hub.createSession("tenant_acme", "sess_01", "https://portal.acme.example.com/login", 1_000)?;

    // 3. Ingest CapSurf DOM/AX tree -> compact LLM prompt + numbered element refs
    const nodes: [2]DomNodeInput = .{
        DomNodeInput { node_id: 10, role: .Input, input_kind: .Email, tag: "input", placeholder: "Work email", css_selector: "input#email" },
        DomNodeInput { node_id: 11, role: .Button, tag: "button", text: "Sign In", css_selector: "button#submit" },
    };
    let compact = hub.ingestDomSnapshot(alloc, "tenant_acme", "sess_01", &nodes, CompactOptions {}, 1_100)?;
    defer compact.deinit();

    // 4. Validate & execute LLM action, then resolve CSS selector for CapSurf dispatch
    let verdict = hub.executeAction(alloc, ActionRequest {
        tenant_id: "tenant_acme",
        session_id: "sess_01",
        kind: .TypeText,
        ref_id: 1,
        text_value: "agent@acme.example.com",
        now_ms: 1_200,
    })?;
    defer verdict.deinit();

    if (verdict.allowed) {
        let target = hub.resolveElementRef(alloc, "tenant_acme", "sess_01", 1)?;
        defer target.deinit();
        // Dispatch target.css_selector ("input#email") to CapSurf headless runtime
    }

    // 5. Hibernate session into RFC 8878 Zstd ("BRK1") archive
    const archive = hub.exportTenantArchive(alloc, "tenant_acme")?;
    defer alloc.free(archive);
}
```

## License

MIT
