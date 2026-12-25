# `@cap/plugin-sdk`

Pure-CP Strict-RAII Plugin SDK for multi-tenant Capdux Container / Dux runtimes.

## Features

- **`definePlugin` & Capability Bitmasks**: Fine-grained capability flags (`CAP_TOOL`, `CAP_HOOK`, `CAP_AUTH`, `CAP_PROVIDER`, `CAP_MODEL`, `CAP_VCS`, `CAP_ARTIFACT`, `CAP_WEBSEARCH`, `CAP_WORKTREE`, etc.) backed by `@agent/skillSandbox`.
- **`ToolSchemaBuilder` & Draft-07 Validation**: Declarative JSON Schema Draft-07 construction and payload validation.
- **23-Scope Priority Hook Dispatcher**: Deterministic priority-ordered hook execution across 23 lifecycle scopes.
- **`PluginKvStorage`**: Isolated per-plugin key-value storage with deterministic RAII cleanup.

## Usage

```cp
import { PluginSdkError, CAP_TOOL, CAP_HOOK } from "@cap/plugin-sdk";
```

## Testing

```bash
cap test cap/test/testCapPluginSdk.cp
```
