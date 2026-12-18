# `@agent/codeWorkspace`

Pure-CP, zero-C/FFI multi-tenant **Coding Agent Workspace, Precision Patch & RepoMap Engine** with deterministic `~init()` / `deinit()` RAII, strict path sandbox jail, atomic Unified Diff / `SEARCH/REPLACE` patching, compact multi-language RepoMap indexing, and Zstd (`"CWK1"`) checkpoint snapshots — built for CapCode on Capdux.

## Features

- **Strict Tenant Path Sandbox (`TenantPathJail`)**:
  - Canonicalizes relative paths (`./src//main.cp` -> `src/main.cp`) and rejects `..` traversal, null/control-byte injection, Unix/UNC absolute paths, and Windows drive letter prefixes (`C:\...`).
  - Blocks sensitive files by default (`.env`, `.env.*`, `.git/config`, `.git/credentials`, `id_rsa`, `id_ed25519`, `.npmrc`, `.netrc`, `secrets.json`, `*.pem`, `*.key`, `*.p12`, `*.pfx`) and supports custom tenant deny patterns (`addDeniedPattern`).
- **Multi-Tenant In-Memory VFS & Quotas (`CodeWorkspaceHub`)**:
  - Complete physical tenant isolation with per-tenant `max_files`, `max_total_bytes`, and `max_file_bytes` enforcement (`WorkspaceError.QuotaExceeded`).
  - Revision audit trail (`RevisionRecord`) and dirty changeset export (`exportChangeset` / `markTenantClean`).
- **Atomic Precision Patch Engine (`applyUnifiedPatch` / `applySearchReplace` / `applySearchReplaceBlocks`)**:
  - Multi-hunk Unified Diff (`@@ -a,b +c,d @@`) with strict context (`' '`) and deletion (`'-'`) line verification.
  - Exact `SEARCH/REPLACE` and multi-block `<<<<<<< SEARCH` / `=======` / `>>>>>>> REPLACE` patching with optional uniqueness enforcement (`AmbiguousMatch`).
  - **Atomic rollback**: if any hunk, search block, or quota check fails, the target file and tenant byte counters remain 100% untouched.
- **Compact Multi-Language RepoMap (`buildRepoMap`)**:
  - Zero-FFI symbol skeleton scanner for `.cp`, `.zig`, `.rs`, `.ts`/`.tsx`, `.js`/`.jsx`, and `.py`.
  - Query keyword-weighted relevance ranking with deterministic alphabetical tie-breaking and strict `max_chars` / `max_tokens_est` budget trimming.
- **Zstd Checkpoint Snapshot & Restore (`snapshotTenant` / `restoreTenant`)**:
  - Serializes a tenant's complete workspace tree, quota, and revision history into a `"CWK1"` binary payload compressed via `cap:pack` (RFC 8878 Zstd) for one-click rollback and lossless Capdux hibernation wake-up.

## Quick Example

```cp
const std = @import("std");
import { CodeWorkspaceHub, RepoMapOptions } from "@agent/codeWorkspace";

const alloc = std.heap.page_allocator;
let hub = CodeWorkspaceHub.init(alloc);
defer hub.deinit();

* = hub.writeFile("tenant-acme", "src/router.cp", "pub struct Router {\n    port: u16,\n}\n", 1_000)?;
* = hub.applySearchReplace("tenant-acme", "src/router.cp", "port: u16,", "port: u16,\n    tls: bool,", true, 1_100)?;

let map = hub.buildRepoMap(alloc, "tenant-acme", RepoMapOptions { query: "Router", max_chars: 1024 })?;
defer map.deinit(alloc);

let snap = hub.snapshotTenant(alloc, "tenant-acme")?;
defer snap.deinit(alloc);
```

## License

MIT
