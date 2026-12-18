# `@agent/codeSession`

100% 纯 CP、零 C/FFI 依赖的多租户 **编程智能体会话树、LSP 诊断缓存与多模型 Provider 路由器**，具备确定性 `~init()` / `deinit()` RAII 与 Zstd（`"CSN1"`）会话休眠快照能力，与 `@agent/codeWorkspace` 共同组成 CapCode 在 Capdux 上的生产级底座。

## 核心特性

- **多租户树状会话与分支（`SessionStore` / `SessionNode`）**：
  - 严格按 `tenant_id` 隔离，支持 `System` / `User` / `Assistant` / `ToolCall` / `ToolResult` 消息角色与 `input_tokens` / `output_tokens` / `cost_micros` 细粒度计费统计。
  - 支持从任意历史节点分叉（`forkSession` / `forkSessionWithId`，深拷贝父链且与原会话完全隔离）、无损回退（`rewindTo`）及会话内侧分支（`appendMessageAt`）。
  - 支持按 `max_tokens` 预算提取线性上下文（`buildLinearHistory`），优先保留前导 System Prompt 并贪心保留最近轮次。
- **多租户 LSP / 编译器诊断缓存（`DiagnosticCache`）**：
  - 按 `tenant_id + file_path + content_hash`（FNV-1a 64-bit `computeContentHash`）存储结构化诊断条目（`severity`, `line`, `col`, `code`, `message`, `suggestion`）。
  - 文件内容 hash 变更自动判定缓存过期（`isCacheFresh` / `getFileDiagnostics` / `invalidateIfStale`），支持原子批量替换单文件诊断及按 `Error > Warning > Info > Hint` 排序、严格受 `max_chars` 限制的 LLM 诊断摘要生成（`formatDiagnosticsForPrompt`）。
- **多模型 Provider 统一路由与 3-Strike 熔断降级（`ModelRouter`）**：
  - 统一抽象 `OpenAI` / `Anthropic` / `DeepSeek` / `Ollama` / `Custom` 模型端点，支持上下文窗口、工具调用能力、能力档位（`Fast` / `Coding` / `Reasoning`）与成本上限约束过滤。
  - 内置 3-strike 连续失败熔断器与冷却期半开恢复（`selectModel` / `recordSuccess` / `recordFailure`），主模型熔断时自动沿 `fallback_model_id` 链及全局优先级/成本最优候选平滑降级。
- **Zstd `"CSN1"` 会话休眠快照与跨实例唤醒（`hibernateSession` / `thawSession`）**：
  - 基于 `cap:pack`（RFC 8878 Zstd）将多节点多分支会话树无损序列化归档，支持在全新 `SessionStore` 实例中恢复并继续追加与分叉。

## 快速示例

```cp
const std = @import("std");
import { SessionStore, MessageInput } from "@agent/codeSession";

const alloc = std.heap.page_allocator;
let store = SessionStore.init(alloc);
defer store.deinit();

store.createSession("tenant-acme", "sess-1", "排查内存问题", 1_000)?;
* = store.appendMessage("tenant-acme", "sess-1", MessageInput {
    role: .System,
    content: "你是 CapCode 资深系统工程师。",
    input_tokens: 20,
    timestamp_ms: 1_001,
})?;

let snap = store.hibernateSession(alloc, "tenant-acme", "sess-1")?;
defer snap.deinit(alloc);
```

## 开源协议

MIT
