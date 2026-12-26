# `@agent/acp`

Pure-CP, zero-FFI, Strict-RAII **Agent Client Protocol (ACP)** wire codec, dialect adapters, and seamless **Structured Chat <-> Raw Terminal** session state machine with deterministic `~init()` / `deinit()` cleanup and zero memory leaks.

## Core Modules

- **Wire Protocol (`protocol.cp`)**:
  - `AcpDialectKind` (`Generic`, `CapCode`, `ClaudeCode`, `Antigravity`, `OpenCode`, `Codex`) with `asName()` / `fromName()`.
  - `AcpMethod` (`Initialize`, `SessionNew`, `SessionLoad`, `SessionPrompt`, `SessionCancel`, `SessionUpdate`, `SessionRequestPermission`, `ElicitationComplete`, `Unknown`) with `asWireName()` / `fromWireName()`.
  - `AcpStopReason`, `AcpUpdateKind`, `AcpContextUsage` (`usagePct()`), and `AcpUsageLimit`.
  - Strict JSON-RPC 2.0 NDJSON codec: `AcpRpcFrame`, `encodeAcpRequest`, `encodeAcpNotification`, `encodeAcpPermissionReply`, and `parseAcpRpcFrame` with RFC 8259 string/brace scanning and surrogate-pair UTF-8 decoding.
- **Session State Machine (`session.cp`)**:
  - `AcpSessionState` tracking `session_id`, `host_id`, `workspace_path`, `dialect`, `view_mode` (`StructuredChat` / `RawTerminal`), active turn lifecycle, HITL permission approval queue (`AcpPendingApproval`), active/background tool calls (`AcpActiveToolCall`), child/subagent sessions (`AcpChildSession`), context usage, quota limits, and PTY binding (`terminal_pty_id`).
  - Seamless `switchViewMode` toggling between structured chat and raw terminal without losing session identity, pending approvals, or PTY attachment.
  - Full JSON status snapshot via `serializeStatusJson(alloc)`.

## Quick Example

```cp
const std = @import("std");
import {
    AcpDialectKind,
    AcpMethod,
    AcpStopReason,
    encodeAcpRequest,
    parseAcpRpcFrame,
    AcpViewMode,
    AcpSessionState,
} from "@agent/acp";

const alloc = std.heap.page_allocator;

let req = encodeAcpRequest(alloc, 1, .SessionPrompt, "{\"sessionId\":\"sess-1\",\"text\":\"hello\"}")?;
defer req.deinit();

let frame = parseAcpRpcFrame(alloc, req.asSlice())?;
defer frame.deinit();

let sess = AcpSessionState.init(alloc, frame.sessionIdSlice(), "local", "/workspace", .CapCode)?;
defer sess.deinit();

sess.bindTerminalPty(42);
sess.switchViewMode(.RawTerminal);
sess.startTurn("turn-1")?;
sess.finishTurn(.EndTurn);
```

## License

MIT
