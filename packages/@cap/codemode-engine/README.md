# `@cap/codemode-engine`

Pure-CP Strict-RAII CodeMode execution engine for sandboxed tool-calling, retrieval, OpenAPI planning, and image inspection.

## Features

- **AST Tool-Call Scanner**: Static extraction and validation of tool invocations with call-limit and timeout guards.
- **BM25 Tool Search**: Relevance-ranked tool discovery (`BM25_K1`, `BM25_B`, brevity boost, and prefix weighting).
- **OpenAPI 3.x Request Planner**: Path/query/header parameter resolution, auth carrier validation, and response size bounds.
- **Browser Tunnel & Snapshot Codec**: Pending ticket management and `CMSNAP1` snapshot framing.
- **Photon Image Header Parser**: Zero-FFI PNG/JPEG/GIF/WebP dimension and passthrough budget analysis.

## Usage

```cp
import { EngineError, DEFAULT_SEARCH_LIMIT } from "@cap/codemode-engine";
```

## Testing

```bash
cap test cap/test/testCapCodemodeEngine.cp
```
