# `@cap/agent-schema-guard`

100% 纯 CP、零 FFI、多租户 LLM 结构化输出 **JSON 自动提取与修复**、**递归 JSON Schema 强校验与 JSONPath 精准诊断**、**一键自愈重试提示词生成**、**版本化 Schema 注册表**与 **RFC 8878 Zstd（`"SCG1"`）冷归档**引擎。

专为生产级 AI Agent 管线（CapClaw 工具调用、CapCode 结构化补丁、CapSurf 动作计划、Harness DAG 编排）打造，全量采用显式 `std.mem.Allocator` 与幂等 `~init()`/`deinit()` RAII，经 `std.heap.DebugAllocator(.{})` 严格验证 **0 bytes leaked**。

---

## 核心能力

1. **确定性 LLM JSON 提取与自动修复（`extractAndRepairJson`）**
   - 自动剥离大模型输出前后的自然语言废话与 Markdown ```` ```json ... ``` ```` 代码围栏（包含流式截断导致的未闭合围栏）。
   - 自动修复尾随逗号（trailing commas）、单引号字符串、未加引号的对象键名、字符串内未转义换行/制表符/控制字符、`//` 与 `/* ... */` 注释、Python 风格字面量（`True`/`False`/`None`）、悬空属性键以及流式截断导致的缺失闭合 `}`/`]`。
   - 经严格 RFC 8259 解析器（`parseStrictJson`）二次验真，确保输出 100% 为合法 JSON，并返回结构化修复动作审计清单（`RepairAction`）。

2. **递归 JSON Schema 强校验与自愈提示词生成（`validateJsonAgainstSchema` & `renderRepairPrompt`）**
   - 支持核心 JSON Schema 关键字：`type`（`object`/`array`/`string`/`integer`/`number`/`boolean`/`null` 及联合类型数组）、`required`、`properties`、`additionalProperties: false`、`items`、`enum`（深度等值比对）、`minLength`/`maxLength`（按 UTF-8 码点计数）、`minimum`/`maximum`、`minItems`/`maxItems`。
   - 输出精确到 JSONPath（如 `$.steps[1].action`）的违规详情，并一键渲染高信噪比自愈重试提示词（`renderRepairPrompt`），助力 LLM 单轮精准修正。

3. **多租户版本化 Schema 注册表（`SchemaGuardHub`）与 RFC 8878 Zstd（`"SCG1"`）冷归档**
   - 按租户严格隔离注册多版本 Schema（`registerSchema`/`setSchemaMode`/`deleteSchemaVersion`/`deleteTenant`），支持 `ValidationMode.Strict` 与 `ValidationMode.AutoRepair` 双模式、租户级与全局通过/修复/拒绝统计指标及 Markdown 报告渲染。
   - 基于 `cap:pack` Zstd 与 36 字节双 FNV-1a64 自校验帧头实现全量与单租户归档（`exportArchive`/`exportTenantArchive`/`importArchive`/`inspectArchiveHeader`），支持单比特篡改检测（`ChecksumMismatch`）与跨实例原子无损冷恢复。

---

## 快速上手

```cp
const std = @import("std");
import {
    SchemaGuardHub,
    ValidationMode,
} from "@cap/agent-schema-guard";

pub fn run(alloc: std.mem.Allocator): void! {
    let hub = SchemaGuardHub.init(alloc);
    defer hub.deinit();

    const schema =
        "{\"type\":\"object\",\"additionalProperties\":false,\"required\":[\"action\",\"target\"]," ++
        "\"properties\":{\"action\":{\"type\":\"string\",\"enum\":[\"click\",\"navigate\"]}," ++
        "\"target\":{\"type\":\"string\",\"minLength\":1}}}";

    * = hub.registerSchema("tenant-a", "browser_step", "1.0.0", schema, ValidationMode.AutoRepair, "浏览器动作步骤")?;

    const raw_llm = "好的，动作计划如下：\n```json\n{'action': 'click', 'target': '#submit',}\n```";
    let res = hub.guardOutput(alloc, "tenant-a", "browser_step", "1.0.0", raw_llm)?;
    defer res.deinit();

    if (res.valid) {
        // res.normalized_json == "{\"action\":\"click\",\"target\":\"#submit\"}"
    } else {
        // 将 res.repair_prompt 直接回传 LLM 进行单轮自愈重试
    }
}
```

## 测试验收

```bash
cap test -m cap/test/testCapAgentSchemaGuard.cp
```

## 开源协议

MIT
