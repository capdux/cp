# `@cap/util-core`

Pure-CP Strict-RAII core utility library absorbed from OpenCode's utility layer for Dux / Capdux Container runtimes.

## Features

- **Zero manual heap allocations**: 100% Pure Safe CP using `cap:col` (`OwnedBytes`, `ManagedVec`, `ManagedStringMap`), `cap:fs`, and `cap:crypto`.
- **Path & File Utilities**: path normalization, sampled file checksums (`DEFAULT_SAMPLED_CHECKSUM_LIMIT`, `SAMPLED_CHUNK_SIZE`), binary/text detection, and file-lock coordination (`DEFAULT_FLOCK_STALE_MS`, `DEFAULT_FLOCK_TIMEOUT_MS`).
- **Encoding & Identifiers**: Base64 helpers, SHA-1/SHA-256 digests, UUID generation, slug/format helpers, and bounded queues.

## Usage

```cp
import { UtilCoreError, MAX_LINE_NUMBER } from "@cap/util-core";
```

## Testing

```bash
cap test cap/test/testCapUtilCore.cp
```
