# `@agent/usageLedger`

Pure-CP, zero-FFI multi-tenant **LLM usage metering and billing ledger** with overflow-safe 128-bit micro-USD pricing, sliding-window and monthly quota enforcement, RFC 4180 CSV/JSON invoice export, and RFC 8878 Zstd 0B-hibernation snapshot persistence.

## Features

- **Exact 128-bit Micro-USD Arithmetic**: `computeUsageCostMicroUsd` and `ModelPrice` compute input, cached-input, and output token costs without floating-point drift.
- **Per-Tenant & Per-Model Rollups + Budget Guards**: `recordUsage`, `recordUsageWithCost`, `rollupTenant`, `rollupByModel`, `checkMonthlyLimit`, and `checkWindowLimit`.
- **Invoice Export & Zstd Cold Snapshots**: `exportTenantCsv`, `exportTenantJson`, `exportJson`/`importJson`, and `exportZstdSnapshot`/`importZstdSnapshot` for lossless 0B-RAM hibernation.
- **Deterministic RAII & Zero-Leak**: Verified under `std.heap.DebugAllocator(.{})` (0 bytes leaked).

## Quick Example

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

## Verification

```bash
cap test -m cap/test/testCapUsageLedger.cp
```
