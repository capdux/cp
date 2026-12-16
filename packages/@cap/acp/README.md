# `@cap/acp`

Pure-CP **Agent Client Protocol (ACP)** JSON-RPC 2.0 wire codec and session lifecycle bridge.  
Drop-in CP replacement for `@agentclientprotocol/sdk` (`v2.1.0`, `Apache-2.0`) with zero C/FFI dependencies and zero `anyopaque`.

## Features

- **Strict Zero-Copy JSON-RPC 2.0 Parser** (`parseAcpFrame`): Validates `"jsonrpc": "2.0"`, classifies `Request` / `Response` / `Notification` / `ErrorResponse`, maps all ACP methods (`initialize`, `session/new`, `session/load`, `session/prompt`, `session/cancel`, `session/update`, `fs/read_text_file`, `fs/write_text_file`, `terminal/create`, `session/request_permission`), and rejects malformed JSON or trailing garbage.
- **Wire Encoders**: `encodeAcpRequest`, `encodeAcpResponse`, `encodeAcpError` (full RFC 8259 string escaping), and `encodeAcpNotification`.
- **Session Lifecycle Bridge** (`AcpSessionBridge`): Fixed-capacity inline session registry (64 concurrent sessions, zero heap leaks), `protocolVersion` negotiation, `createSession` / `cancelSession` / `isCancelled` / `closeSession`, and `handleFrame(alloc, json)` dispatching `initialize`, `session/new`, `session/cancel`, and `session/prompt`.

## Quick Start

```cp
import {
    AcpMethod,
    encodeAcpRequest,
    parseAcpFrame,
    AcpSessionBridge,
} from "@cap/acp";

let bridge = AcpSessionBridge.init();
const req = encodeAcpRequest(alloc, 1, AcpMethod.Initialize, "{\"protocolVersion\":1}")?;
defer alloc.free(req);

const resp = bridge.handleFrame(alloc, req)?;
defer alloc.free(resp);

const parsed = parseAcpFrame(resp)?;
```

## License

Apache-2.0 (aligned with upstream `@agentclientprotocol/sdk@2.1.0`).
