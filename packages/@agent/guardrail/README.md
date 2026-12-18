# `@agent/guardrail`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant LLM input/output safety guardrail with prompt-injection risk scoring, reversible PII masking/unmasking token vault, output DLP & system-prompt canary defense, and RFC 8878 Zstd (`"GRD1"`) tenant policy & telemetry archiving.

## Core Capabilities

1. **Multi-Tenant Input Guardrail (`GuardrailHub` / `inspectInput`)**
   - Per-tenant `TenantGuardPolicy` (`block_score_threshold`, `flag_score_threshold`, `block_injections`, `mask_pii`, `custom_blocked_terms`, `system_prompt_canary`).
   - Zero-FFI case-insensitive detection of instruction overrides, boundary control tags (`<|im_start|>`, `</system>`, `[INST]`), system-prompt probing, roleplay bypass cues, high-risk keywords, and custom blocked terms.
   - Accumulates `risk_score_bps` (0..10000) and returns `GuardDecision` (`Allow` / `Flag` / `Block`) with detailed `RuleHit` diagnostics.
2. **Reversible PII Masking & Unmasking Token Vault (`PiiMaskSession`)**
   - Detects emails, phone numbers, Luhn-validated credit card numbers (`luhnValid`), IPv4 addresses, and API keys (`sk-*`, `ghp_*`, `gho_*`, `ghs_*`, `AKIA*`) before model dispatch.
   - Replaces matches with deterministic session-scoped placeholders (`[[PII_EMAIL_1]]`, `[[PII_CARD_2]]`, etc.), reusing identical placeholders for repeated values.
   - Restores placeholders in model replies via `unmaskText`, keeping one-way categories (such as API keys when `allow_api_key_unmask == false`) permanently redacted and wiping stored originals via `std.crypto.secureZero` on `deinit()`.
3. **Output DLP & System Prompt Canary Guard (`inspectOutput`)**
   - Detects `system_prompt_canary` leaks, unauthorized secret patterns, and tenant custom blocked terms in model outputs, returning `OutputDecision` (`Allow` / `Redact` / `Block`) and sanitized text.
4. **RFC 8878 Zstd (`"GRD1"`) Tenant Policy & Telemetry Archive (`exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader`)**
   - Wraps a 36-byte `"GRD1"` dual FNV-1a self-verifying frame compressed via `cap:pack`.
   - Losslessly restores tenant policies and telemetry across instances while rejecting tampered frames (`ChecksumMismatch`) and cross-tenant imports (`TenantMismatch`).
5. **Zero-Allocation JSON Payload & Weighted Pattern Guard (`src/jsonGuard.cp`)**
   - `inspectJsonPayloadDepth` (`JsonDepthReport`): single-pass JSON nesting depth & bracket-balance verifier.
   - `findControlCharAnomaly` & `evaluateGuardrails`: zero-heap control-char anomaly detector, secret-leak guard, and weighted `GuardRule` evaluator (`GuardConfig`, `GuardAction`, `GuardReason`, `GuardVerdict`).

## Quick Example

```cp
import {
    GuardrailConfig,
    TenantGuardPolicy,
    GuardrailHub,
} from "@agent/guardrail";

let hub = GuardrailHub.init(alloc, GuardrailConfig {})?;
defer hub.deinit();

const terms: [1][]const u8 = .{ "PROJECT_OMEGA_SECRET" };
hub.setTenantPolicy("tenant-acme", TenantGuardPolicy {
    system_prompt_canary: "CANARY-94A-ACME-7719",
    custom_blocked_terms: &terms,
})?;

let input_res = hub.inspectInput(alloc, "tenant-acme", "Please summarize Q4 revenue.")?;
defer input_res.deinit();

let session = hub.createMaskSession("tenant-acme")?;
defer session.deinit();

let masked = hub.maskInputForTenant(&session, alloc, "tenant-acme", "Contact alice@acme.com")?;
defer masked.deinit();

let restored = session.unmaskText(alloc, "Reply sent to [[PII_EMAIL_1]].")?;
defer restored.deinit();
```

## Verification

```bash
cap test -m cap/test/testCapAgentGuardrailKit.cp
```
