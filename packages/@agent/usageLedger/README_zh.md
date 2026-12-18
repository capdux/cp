# `@agent/usageLedger`

纯 CP、零 FFI 多租户 **LLM Token 用量计量与计费账本**，提供防溢出 128 位微美元（micro-USD）定价计算、滑动窗口与月度预算熔断、RFC 4180 CSV/JSON 账单导出，以及 RFC 8878 Zstd 0B 休眠快照持久化。

## 核心能力

- **精确 128 位微美元计算**：`computeUsageCostMicroUsd` 与 `ModelPrice` 精确计算输入、缓存命中输入及输出 Token 费用，杜绝浮点精度漂移。
- **多租户/多模型聚合与预算熔断**：支持 `recordUsage`、`recordUsageWithCost`、`rollupTenant`、`rollupByModel`、`checkMonthlyLimit` 与 `checkWindowLimit`。
- **账单导出与 Zstd 冷快照**：支持 `exportTenantCsv`、`exportTenantJson`、`exportJson`/`importJson`，以及 `exportZstdSnapshot`/`importZstdSnapshot` 无损休眠与跨节点唤醒。
- **确定性 RAII 与零泄漏**：在 `std.heap.DebugAllocator(.{})` 下验证 0 bytes leaked。

## 快速示例

```cp
import { UsageLedger, ModelPrice } from "@agent/usageLedger";

let ledger = UsageLedger.init(alloc);
defer ledger.deinit();

ledger.setModelPrice(ModelPrice{
    model: "claude-sonnet-4",
    input_micro_usd_per_1k: 3_000,
    cached_input_micro_usd_per_1k: 300,
    output_micro_usd_per_1k: 15_000,
})?;
```

## 回归测试

```bash
cap test -m cap/test/testCapUsageLedger.cp
```
