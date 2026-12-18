# `@agent/codeSession`

Pure-CP, zero-C/FFI multi-tenant **Coding Agent Session Tree, LSP Diagnostic Cache & Multi-Provider Model Router** with deterministic `~init()` / `deinit()` RAII and Zstd (`"CSN1"`) session hibernation — paired with `@agent/codeWorkspace` as the production foundation for CapCode on Capdux.

## Features

- **Multi-Tenant Tree-Structured Sessions (`SessionStore` / `SessionNode`)**:
  - Strict `tenant_id` isolation across sessions with structured roles (`System`, `User`, `Assistant`, `ToolCall`, `ToolResult`) and per-node `input_tokens`, `output_tokens`, and `cost_micros` accounting.
  - Arbitrary historical branching (`forkSession` / `forkSessionWithId`) that deep-clones the ancestor chain without mutating the parent session, plus non-destructive branch rollback (`rewindTo`) and in-session side branches (`appendMessageAt`).
  - Token-budgeted linear context extraction (`buildLinearHistory`) that preserves leading `System` prompts first and greedily retains the most recent turns within `max_tokens`.
- **Multi-Tenant LSP / Compiler Diagnostic Cache (`DiagnosticCache`)**:
  - Keyed by `(tenant_id, file_path, content_hash)` using deterministic FNV-1a 64-bit hashing (`computeContentHash`).
  - Automatic staleness detection (`isCacheFresh`, `getFileDiagnostics`, `invalidateIfStale`) when file content changes, atomic per-file batch replacement (`replaceFileDiagnostics`), and `Error > Warning > Info > Hint` prioritized LLM prompt formatting under `max_chars` (`formatDiagnosticsForPrompt`).
- **Multi-Provider Model Router & 3-Strike Circuit Breaker (`ModelRouter`)**:
  - Unified registry for `OpenAI`, `Anthropic`, `DeepSeek`, `Ollama`, and `Custom` models with `context_window`, `input_price_per_m`, `output_price_per_m`, `supports_tools`, and `capability_tier` (`Fast` / `Coding` / `Reasoning`).
  - Automatic routing by task constraints and 3-strike circuit breaker health state (`selectModel`, `recordSuccess`, `recordFailure`), walking explicit `fallback_model_id` chains and recovering automatically after cooldown.
- **Zstd `"CSN1"` Session Hibernation & Cross-Instance Thaw (`hibernateSession` / `thawSession`)**:
  - Compresses multi-branch session trees via `cap:pack` (RFC 8878 Zstd) into a portable `"CSN1"` binary archive for lossless restoration and continued appending/forking in a fresh `SessionStore` instance.

## Quick Example

```cp
const std = @import("std");
import {
    SessionStore,
    MessageInput,
    DiagnosticCache,
    DiagnosticInput,
    computeContentHash,
    ModelRouter,
    ModelSpec,
    RouteRequest,
} from "@agent/codeSession";

const alloc = std.heap.page_allocator;
let store = SessionStore.init(alloc);
defer store.deinit();

store.createSession("tenant-acme", "sess-1", "Fix parser bug", 1_000)?;
const n1 = store.appendMessage("tenant-acme", "sess-1", MessageInput {
    role: .System,
    content: "You are CapCode.",
    input_tokens: 12,
    timestamp_ms: 1_001,
})?;

let snap = store.hibernateSession(alloc, "tenant-acme", "sess-1")?;
defer snap.deinit(alloc);
```

## License

MIT
