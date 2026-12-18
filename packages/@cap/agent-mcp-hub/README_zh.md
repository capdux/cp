# @cap/agent-mcp-hub

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 **MCP（Model Context Protocol）** 工具目录、共享只读 Schema 池、三级风险门禁与 HITL 审批路由、JSON-RPC 2.0 编解码及 RFC 8878 Zstd（`"MCP1"`）租户快照引擎。

## 核心能力

1. **共享只读工具 Schema 池 + 租户零拷贝绑定（`McpHub` / `McpServerSpec` / `McpToolSpec`）**
   - 全局公共 MCP Server（如 `filesystem`、`github`、`postgres`）的工具描述与 JSON Schema 仅在内存中存储一份；
   - 上万租户通过轻量索引零拷贝引用共享工具，同时各自独立维护白名单、黑名单、单工具禁用开关、每分钟限流配额（`max_calls_per_min`）与隔离的私有自定义工具。
2. **三级风险门禁与 HITL 人工审批决策（`ToolRiskLevel` / `AuthDecisionKind`）**
   - 支持 `ReadOnly`、`Mutating`、`Destructive` 三级工具风险分级；
   - `authorizeCall(tenant_id, tool_name, now_ms)` 综合校验租户状态、绑定隔离、白/黑名单、分钟级限流与风险策略，返回 `Allow` / `RequireHitl` / `DenyPolicy` / `RateLimited`。
3. **标准 MCP JSON-RPC 2.0 报文编解码**
   - `encodeToolsListResponse`：生成标准 MCP `tools/list` 响应，严格仅暴露该租户可见且启用的工具；
   - `encodeToolCallRequest` / `parseToolCallRequest`：纯 CP 零 FFI 实现 `tools/call` 报文编解码（支持字符串/数字 ID、JSON 转义与任意嵌套 `arguments` 对象）。
4. **RFC 8878 Zstd（`"MCP1"`）租户配置快照与跨实例恢复**
   - 基于 `cap:pack` RFC 8878 Zstd 与双 FNV-1a 64-bit 校验，支持租户配置快照导出（`exportTenantSnapshot`）、帧头自检（`inspectSnapshotHeader`）与跨实例自动重映射共享服务器的无损恢复（`importTenantSnapshot`）。

## 许可证

MIT
