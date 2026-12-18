# `@cap/agent-memory-graph`

**100% 纯 CP、零 FFI、多租户 AI Agent 双时态知识图谱与情景记忆引擎**，内置函数式事实冲突自动更替、时间旅行多跳 BFS 子图检索、最短路径推理、紧凑 LLM 上下文渲染、Markdown 运维报表与 RFC 8878 Zstd（`"MGR1"`）冷归档。

与 `@cap/agent-rag-index`（向量/BM25 检索）深度互补，为 **CapClaw / CapCode / CapRead / Capdux** 提供 Zep/Graphiti 级别的多租户结构化长期关系记忆。

## 核心能力

1. **多租户实体与双时态有向关系三元组（`MemoryGraphHub`）**：
   - 物理隔离的多租户图谱分区（`ensureTenant` / `removeTenant` / `hasTenant`），跨租户严格不可见。
   - 支持带类型、摘要、版本计数、属性键值对与基点置信度（`0..10_000` bps）的实体节点（`upsertEntity` / `getEntity` / `removeEntity` / `listEntities` / `searchEntitiesByType` / `findEntitiesByName`）。
   - 有向关系边携带双时态有效期 `[valid_from_ms, valid_until_ms)`（`NO_EXPIRY_MS = 0` 表示持续有效）、录入时间 `recorded_at_ms`、情景来源 `source_episode_id`，并支持手动失效（`invalidateRelation`）。
2. **事实冲突自动更替与完整历史谱系（`assertFunctionalFact`）**：
   - 针对单值函数关系（如 `prefers_model`、`owned_by`、`current_role`、`default_vcs`），写入新事实时自动封闭旧关系的 `valid_until_ms = new_valid_from_ms`，将状态切换为 `EdgeStatus.Superseded` 并写入 `superseded_by_edge_id` 谱系指针，绝不丢失历史记忆。
   - 通过 `getFactHistory` 按时间升序回放任意 `(source_id, relation)` 的完整演化链。
3. **时间旅行多跳子图检索与最短路径推理（`traverseNeighborhood` / `findShortestPath` / `renderSubgraphContext`）**：
   - 支持按任意历史时间点 `as_of_ms` 进行有界深度、防环的 BFS 多跳邻域遍历（支持 `Outgoing` / `Incoming` / `Both` 方向、关系类型与最低置信度过滤）。
   - 支持按时间切片查找实体间最短关系路径（`findShortestPath`）。
   - 内置 `renderSubgraphContext`，将检索子图直接渲染为带 `max_chars` 预算控制的紧凑 LLM Prompt 上下文文本。
4. **RFC 8878 Zstd（`"MGR1"`）冷归档与原子无损恢复**：
   - 36 字节双 FNV-1a64 自校验 `"MGR1"` 二进制帧头，基于 `cap:pack` 实现高压缩比冷存储。
   - 支持全量导出（`exportArchive`）与单租户隐私隔离导出（`exportTenantArchive`）、单比特篡改检测（`ChecksumMismatch`）及跨实例分阶段原子无损恢复（`importArchive`）。
   - 全量显式 `std.mem.Allocator` + 幂等 `~init()`/`deinit()` RAII，经 `std.heap.DebugAllocator(.{})` 验证 **0 bytes leaked**。

## 快速上手

```cp
const std = @import("std");
import {
    MemoryGraphHub,
    EntityInput,
    RelationInput,
    TraversalOptions,
    ContextRenderOptions,
    renderSubgraphContext,
} from "@cap/agent-memory-graph";

pub fn main(): void! {
    let gpa = std.heap.DebugAllocator(.{}).init;
    defer _ = gpa.deinit();
    const alloc = gpa.allocator();

    let hub = MemoryGraphHub.init(alloc)?;
    defer hub.deinit();

    // 1. 写入实体
    let u = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "user:alice",
        entity_type: "user",
        name: "Alice",
        summary: "首席 AI 架构师",
        now_ms: 1_000,
    })?;
    defer u.deinit();

    let m1 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "model:sonnet",
        entity_type: "model",
        name: "Claude Sonnet",
        now_ms: 1_000,
    })?;
    defer m1.deinit();

    let m2 = hub.upsertEntity(alloc, EntityInput {
        tenant_id: "acme",
        entity_id: "model:gemini",
        entity_type: "model",
        name: "Gemini Pro",
        now_ms: 1_000,
    })?;
    defer m2.deinit();

    // 2. 写入单值函数事实：新事实自动更替旧事实并保留完整谱系
    let f1 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "acme",
        edge_id: "pref-1",
        source_id: "user:alice",
        relation: "prefers_model",
        target_id: "model:sonnet",
        fact_text: "Alice 在 Q1 偏好使用 Sonnet",
        valid_from_ms: 1_000,
    })?;
    defer f1.deinit();

    let f2 = hub.assertFunctionalFact(alloc, RelationInput {
        tenant_id: "acme",
        edge_id: "pref-2",
        source_id: "user:alice",
        relation: "prefers_model",
        target_id: "model:gemini",
        fact_text: "Alice 在 Q2 切换为 Gemini Pro",
        valid_from_ms: 5_000,
    })?;
    defer f2.deinit();

    // 3. 时间旅行查询：在 t=2_000 时刻精确看到 Q1 历史事实并渲染 LLM 上下文
    let sub = hub.traverseNeighborhood(alloc, "acme", "user:alice", TraversalOptions {
        as_of_ms: 2_000,
        max_depth: 2,
        direction: .Outgoing,
    })?;
    defer sub.deinit();

    const ctx = renderSubgraphContext(alloc, sub, ContextRenderOptions {
        max_chars: 1_024,
    })?;
    defer alloc.free(ctx);
    std.debug.print("{s}\n", .{ctx});
}
```

## 许可证

MIT
