# `@agent/billing`

100% 纯 CP、零 FFI、确定性 `~init()`/`deinit()` RAII 的多租户 AI Agent **微美元整数复式记账、Token 计量与账单结算引擎**，专为 Capdux / CapClaw / CapCode 商业化 SaaS 打造。

## 核心能力

1. **64 位微美元精确整数计量（`PricingCatalog` 与 `calculateUsageCostMicroUsd`）**
   - 全程采用有符号 64 位整数微美元（`i64` micro-USD，`$1.00 = 1,000,000 u$`），中间乘法使用 `i128` 搭配确定性四舍五入，彻底消除浮点舍入漂移与 64 位溢出风险。
   - 精确区分 `input_tokens`、`cached_input_tokens`（支持 Prompt Cache 90% 折扣计费与缓存节省额统计）、`output_tokens`、`reasoning_tokens`，以及工具按次/按 KB 单价。
   - 支持按租户定制基点费率（`rate_bps`，`10_000 = 100%`，例如 `8_500` 表示企业 85 折、`11_000` 表示渠道 10% 加价）。
   - 内置常用模型与工具价格预置（`claude-sonnet-4`、`gemini-2.5-pro`、`gpt-4.1`、`deepseek-r1`、`web_search`、`code_sandbox`、`browser_render`）。

2. **多租户复式预付费账本（`BillingLedgerHub`）**
   - 严格按 `tenant_id` 隔离，维护预付余额、信用透支额度（`credit_limit_micro_usd`）、当前预授权冻结额与低余额/透支/额度耗尽告警（`AlertKind`）。
   - 完整复式科目流水：`TopUp`（充值）、`Hold`（预授权冻结）、`Capture`（精确扣费）、`Release`（退还多余冻结/取消冻结）、`UsageCharge`（直接计量扣费）、`Refund`（原路退款，校验累计退款不超过原金额）、`Adjustment`（人工调账）。
   - 内置幂等键去重（`idempotency_key`），网络重试安全返回既有流水不重复扣费，参数冲突返回 `BillingError.IdempotencyConflict`。
   - 高并发防超卖预授权（`holdEstimate` → `settleHold` / `releaseHold` / `reclaimExpiredHolds`）：实耗低于预估时自动释放差额，超支时原子校验可用额度并补扣。
   - 每条流水带 FNV-1a64 链式防篡改哈希，`verifyTenantLedgerChain` 同时校验密码学哈希链与复式余额/冻结平衡不变量。

3. **账期汇总与发票导出（`BillingStatement`、`renderInvoiceMarkdown`、`exportInvoiceJson`）**
   - 按任意时间窗口 `[period_start_ms, period_end_ms]` 聚合租户期初/期末余额、充值、毛消耗、退款、净消耗、Prompt Cache 累计节省金额，以及按模型与按 Agent 的分组统计明细。
   - 支持导出带精确 `$X.XXXXXX` 美元格式的 Markdown 账单，以及符合 RFC 8259 转义规范的标准 JSON 发票（`cap.billing.invoice.v1`）。

4. **RFC 8878 Zstd（`"BLG1"`）防篡改冷归档与恢复**
   - 采用 `cap:pack` 的 Zstd 压缩 + 36 字节双 FNV-1a64 自校验 `"BLG1"` 帧头。
   - 支持全量导出（`exportArchive`）、单租户导出（`exportTenantArchive`）、零分配帧头检查（`inspectArchiveHeader`）、单比特篡改检测（`ChecksumMismatch`）与跨实例原子冷恢复（`importArchive`）。

5. **确定性 RAII 与零内存泄漏**
   - `PricingCatalog`、`BillingLedgerHub`、`BillingStatement` 均采用显式 `std.mem.Allocator` + 幂等 `~init()`/`deinit()`，经 `std.heap.DebugAllocator(.{})` 验收 **0 bytes leaked**。

6. **零分配 64 节点层级预算树与轻量化成本台账（`src/budgetTree.cp`）**
   - `AgentBudgetTree`（`BudgetTreeLimits`、`BudgetTreeNode` / `BudgetNode`、`BudgetSpawnResult`、`BudgetSpendResult`、`BudgetTreeStats`、`BudgetAllocationMode`、`BudgetExceededDimension`）：64 节点父子智能体层级预算分配与级联止损引擎。
   - `CostLedger`（`ModelRateCard`、`UsageEvent`、`AgentCostSummary`、`TopSpender`、`computeUsageCostMicroUsd`、`computeCacheSavingsMicroUsd`、`topSpenders`）：零堆分配微美元用量统计与 Prompt Cache 节省核算。

## 快速上手

```cp
const std = @import("std");
import {
    BillingLedgerHub,
    TenantAccountConfig,
    TokenUsageInput,
    renderInvoiceMarkdown,
    exportInvoiceJson,
} from "@agent/billing";

pub fn main(): void! {
    let gpa: std.heap.DebugAllocator(.{}) = .{};
    const alloc = gpa.allocator();

    {
        let hub = BillingLedgerHub.init(alloc);
        defer hub.deinit();
        hub.registerDefaultPresets()?;

        hub.createTenant(TenantAccountConfig {
            tenant_id: "acme-corp",
            initial_balance_micro_usd: 10_000_000, // $10.00
            credit_limit_micro_usd: 1_000_000,     // $1.00 信用透支额度
            rate_bps: 8_500,                       // 企业 85 折
            low_balance_threshold_micro_usd: 500_000,
            created_at_ms: 1_000,
        })?;

        // 1. 调用前预授权冻结，防止高并发超卖
        const hold = hub.holdEstimate(
            "acme-corp",
            "hold-001",
            "idem-hold-001",
            "coder-agent",
            "claude-sonnet-4",
            500_000,
            2_000,
            30_000,
        )?;

        // 2. 调用后按真实 Token 精确结算并自动释放多余冻结
        const settlement = hub.settleHold(
            "acme-corp",
            "hold-001",
            "idem-settle-001",
            TokenUsageInput {
                model_id: "claude-sonnet-4",
                agent_id: "coder-agent",
                input_tokens: 40_000,
                cached_input_tokens: 200_000,
                output_tokens: 8_000,
                reasoning_tokens: 2_000,
                tool_name: "code_sandbox",
                tool_calls: 2,
                tool_payload_kb: 10,
            },
            2_500,
            "Turn 1 结算",
        )?;

        // 3. 校验租户账本 FNV-1a64 链式哈希与复式平衡
        const chain = hub.verifyTenantLedgerChain("acme-corp")?;
        if (!chain.valid) return error.ChainBroken;

        // 4. 生成账期汇总、Markdown 账单与 JSON 发票
        let stmt = hub.generateStatement(alloc, "acme-corp", 1_000, 3_000, 3_100)?;
        defer stmt.deinit();

        const md = renderInvoiceMarkdown(alloc, stmt)?;
        defer alloc.free(md);

        const json = exportInvoiceJson(alloc, stmt)?;
        defer alloc.free(json);

        // 5. 导出防篡改 RFC 8878 Zstd ("BLG1") 归档
        const archive = hub.exportArchive(alloc)?;
        defer alloc.free(archive);
    }
}
```

## 运行单元测试

```bash
cap test -m cap/test/testCapAgentBillingLedger.cp
```
