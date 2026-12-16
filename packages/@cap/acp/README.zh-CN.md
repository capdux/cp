# `@cap/acp`

纯 CP 实现的 **Agent Client Protocol (ACP)** JSON-RPC 2.0 线协议编解码器与会话生命周期桥接层。  
原位替代 npm `@agentclientprotocol/sdk`（`v2.1.0`，`Apache-2.0`），零 C/FFI 依赖、零 `anyopaque`。

## 核心能力

- **严格零拷贝 JSON-RPC 2.0 解析器**（`parseAcpFrame`）：强制校验 `"jsonrpc": "2.0"`，自动识别 `Request` / `Response` / `Notification` / `ErrorResponse`，完整映射 ACP 标准方法（`initialize`、`session/new`、`session/load`、`session/prompt`、`session/cancel`、`session/update`、`fs/read_text_file`、`fs/write_text_file`、`terminal/create`、`session/request_permission`），拦截畸形 JSON 与尾随脏数据。
- **线协议编码器**：提供 `encodeAcpRequest`、`encodeAcpResponse`、`encodeAcpError`（完整 RFC 8259 字符串转义）与 `encodeAcpNotification`。
- **会话生命周期桥接器**（`AcpSessionBridge`）：内置 64 槽位零堆分配会话表，支持 `protocolVersion` 协议版本协商、`createSession` / `cancelSession` / `isCancelled` / `closeSession` 状态管理，以及 `handleFrame(alloc, json)` 一站式路由分发 `initialize` / `session/new` / `session/cancel` / `session/prompt`。

## 快速上手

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

## 许可证

Apache-2.0（与上游 `@agentclientprotocol/sdk@2.1.0` 保持一致）。
