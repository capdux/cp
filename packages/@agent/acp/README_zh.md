# `@agent/acp`

100% 纯 CP、零 FFI、Strict-RAII 实现的 **Agent Client Protocol (ACP)** 线协议编解码器、多智能体方言适配层与 **结构化聊天（StructuredChat）<-> 原始终端（RawTerminal）** 无缝会话状态机，具备确定性 `~init()` / `deinit()` 资源释放与零内存泄漏保障。

## 核心模块

- **ACP 线协议与词汇表（`protocol.cp`）**：
  - `AcpDialectKind`（`Generic`、`CapCode`、`ClaudeCode`、`Antigravity`、`OpenCode`、`Codex`），支持 `asName()` / `fromName()`。
  - `AcpMethod`（`Initialize`、`SessionNew`、`SessionLoad`、`SessionPrompt`、`SessionCancel`、`SessionUpdate`、`SessionRequestPermission`、`ElicitationComplete`、`Unknown`），支持 `asWireName()` / `fromWireName()`。
  - `AcpStopReason`、`AcpUpdateKind`、`AcpContextUsage`（含 `usagePct()`）及 `AcpUsageLimit`。
  - 严格 RFC 8259 JSON-RPC 2.0 NDJSON 编解码：`AcpRpcFrame`、`encodeAcpRequest`、`encodeAcpNotification`、`encodeAcpPermissionReply` 与 `parseAcpRpcFrame`。
- **Chat <-> Terminal 会话状态机（`session.cp`）**：
  - `AcpSessionState` 统一管理 `session_id`、`host_id`、`workspace_path`、`dialect`、`view_mode`、轮次状态、HITL 审批队列（`AcpPendingApproval`）、工具调用（`AcpActiveToolCall`）、子会话（`AcpChildSession`）、上下文用量、限额状态与 PTY 绑定（`terminal_pty_id`）。
  - `switchViewMode` 支持在结构化聊天与原始终端视图之间无缝切换，完整保留会话标识、审批队列、活跃工具与 PTY 句柄。
  - 提供 `serializeStatusJson(alloc)` 导出完整会话状态快照。

## 快速上手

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

let req = encodeAcpRequest(alloc, 1, .SessionPrompt, "{\"sessionId\":\"sess-1\",\"text\":\"你好\"}")?;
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

## 许可证

MIT
