# `@agent/contextRouter`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户大模型 Prompt Prefix Cache 命中规划、精确 + 词元 3-gram Jaccard 近重复语义响应缓存、自适应 Token 预算上下文裁剪与 RFC 8878 Zstd (`"CTX1"`) 无损租户归档/恢复包。

专为 **CapClaw**、**CapCode** 与 **Harness** 多租户 Agent 运行时打造，直接降低大模型 Token 费用与端到端延迟。

## 核心能力

- **Prompt Prefix Cache 命中规划（`PrefixCachePlanner` / `PrefixPlan`）**：
  - 基于原生 `std.crypto.hash.sha2.Sha256` 计算 `system_prompt`、`tool_schemas` 与多轮消息累积不变前缀指纹（`prefix_sha256_hex`、`base_prefix_sha256_hex`）；
  - 实时计算 `cached_prefix_tokens`、`uncached_suffix_tokens` 与 `estimated_cache_hit_bps`，自动追踪多轮前缀复用并检测前缀漂移（`SystemPromptChanged`、`ToolSchemasChanged`、`HistoryDiverged`）。
- **多租户精确 + 近重复语义响应缓存（`ContextRouterHub` / `CacheLookupResult`）**：
  - 严格按 `(tenant_id, model_id)` 隔离，跨租户零共享、零响应泄露；
  - 优先 O(1) 规范化文本精确命中（`ExactHit`），未命中时走零 FFI 词元 3-gram Jaccard 相似度检索（`SemanticHit`，满足 `similarity_bps >= min_similarity_bps`），内置 TTL 过期与每租户最大条目数 LRU 驱逐；
  - 实时统计 `exact_hits`、`semantic_hits`、`misses`、`evictions`、`expired_evictions`、`saved_prompt_tokens`、`saved_completion_tokens`。
- **自适应 Token 预算上下文裁剪（`compactContextToBudget` / `CompactedContext`）**：
  - 在 `max_context_tokens` 预算内强制保留 System Prompt 与最近 `keep_recent_turns` 轮完整消息；
  - 优先对过长历史工具输出执行头尾保留截断（`[... omitted N chars ...]`），仍超预算时按时间从旧到新折叠中间轮次并输出精确节省统计。
- **RFC 8878 Zstd (`"CTX1"`) 租户缓存归档与跨实例唤醒**：
  - `exportTenantArchive` / `importTenantArchive` / `inspectArchiveHeader` 基于 `cap:pack` 封装 36 字节 `"CTX1"` 双 FNV-1a 自校验帧，跨实例无损恢复缓存条目与统计指标，自动拒绝篡改帧与跨租户恢复。
- **确定性零泄漏 RAII**：
  - 幂等 `~init()` / `deinit()` 确定性内存回收，全场景通过 `std.heap.DebugAllocator(.{})` 0 bytes leaked 验证。
- **零分配工具对压缩、Prompt-Cache 断点与分段预算子模块（`toolPairCompactor`、`cacheBreakpoints`、`sectionBudget`）**：
  - `src/toolPairCompactor.cp`：`validateToolPairIntegrity`、`markOrphanToolMessages`、`planContextCompaction`（`CompactMessage`、`CompactionConfig`、`CompactionPlan`、`ToolPairIntegrityReport`）原子工具调用对完整性校验与压缩规划，以及 `ContextWindowAdvisor`（`ContextStatus`、`ContextReport`）。
  - `src/cacheBreakpoints.cp`：`planPromptCacheBreakpoints` 与 `computePrefixMatchTokens`（`PromptBlockKind`、`PromptBlockDesc`、`CachePlanConfig`、`CachePlanResult`）多轮 Prompt Cache 断点规划与前缀稳定性分析。
  - `src/sectionBudget.cp`：`allocateContextBudget`（`ContextSectionRequest`、`ContextSectionAlloc`、`ContextBudgetSummary`）两阶段优先级 + 加权注水式 Token 预算分配器。

## 快速上手

```cp
const std = @import("std");
import {
    ChatMessage,
    PrefixCachePlanner,
    CachePutInput,
    ContextRouterHub,
    CompactionPolicy,
    compactContextToBudget,
} from "@agent/contextRouter";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    defer * = gpa.deinit();
    const alloc = gpa.allocator();

    // 1. 多轮 Prompt Prefix Cache 命中规划
    let planner = PrefixCachePlanner.init(alloc);
    defer planner.deinit();

    const plan = planner.plan(
        "tenant-acme:sess-01",
        "你是一位严谨的系统架构师助手。",
        &.{ "{\"name\":\"read_file\"}" },
        &.{ ChatMessage { role: .User, content: "检查 build.cp 配置" } },
    )?;
    * = plan;

    // 2. 多租户精确 + 3-gram Jaccard 语义响应缓存
    let hub = ContextRouterHub.init(alloc);
    defer hub.deinit();

    * = hub.putCache(CachePutInput {
        tenant_id: "tenant-acme",
        model_id: "cap-coder-v2",
        query_text: "How do I configure Zstd compression level in Cap pack module?",
        response_text: "Call zstdCompressWithLevel(alloc, data, 3, true) from cap:pack.",
        prompt_tokens: 420,
        completion_tokens: 180,
        now_ms: 1000,
        ttl_ms: 60000,
    })?;

    const hit = hub.lookupCache(
        "tenant-acme",
        "cap-coder-v2",
        "How do I configure Zstd compression level in Cap pack library",
        1500,
        5500,
        alloc,
    )?;
    defer hit.deinit(alloc);

    // 3. 自适应 Token 预算上下文裁剪
    const compacted = compactContextToBudget(alloc, &.{
        ChatMessage { role: .System, content: "你是一位资深系统调试助手。" },
        ChatMessage { role: .User, content: "检查最新测试结果。" },
    }, CompactionPolicy { max_context_tokens: 256, keep_recent_turns: 1 })?;
    defer compacted.deinit(alloc);
}
```

## 运行测试

```bash
cap test -m cap/test/testCapAgentContextRouter.cp
```
