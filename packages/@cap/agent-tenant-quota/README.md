# `@cap/agent-tenant-quota`

Pure-CP, zero-FFI, deterministic `~init()` / `deinit()` RAII multi-tenant resource governance gate for Capdux single-node 10k-tenant hard isolation.

## Core Capabilities

1. **5-Dimensional Multi-Tenant Quota Model (`TenantQuotaHub` / `TenantTier` / `QuotaLimits`)**
   - Preset tiers (`Free` / `Pro` / `Enterprise` / `Custom`) enforcing 5 hard quotas per tenant:
     1. `max_concurrent_runs` — concurrent execution slots with automatic `lease_ttl_ms` zombie-slot reclamation;
     2. `max_rpm` — sliding 60-second request rate limit;
     3. `max_memory_bytes` — hot/warm resident memory ceiling;
     4. `max_storage_bytes` — cold archive/workspace disk ceiling;
     5. `max_daily_cost_micros` — daily LLM spend cap with automatic UTC midnight rollover.
2. **Atomic Admission & Lease Lifecycle (`acquireRunLease` / `releaseRunLease` / `renewRunLease` / `reclaimExpiredLeases`)**
   - Single atomic admission gate verifying tenant suspension (`TenantSuspended`), concurrency slots (`ConcurrencyLimitExceeded`), sliding RPM (`RateLimitExceeded`), memory/storage ceilings (`MemoryQuotaExceeded` / `StorageQuotaExceeded`), daily cost budget (`DailyCostQuotaExceeded`), and cluster capacity before issuing a monotonic `lease_id`.
   - Real-time usage & governance APIs: `updateMemoryUsage`, `updateStorageUsage`, `recordCost`, `suspendTenant`, `resumeTenant`, `canAdmit`, `getTenantSnapshot` (with basis-point utilization metrics), and `listHotTenants`.
3. **Cluster-Wide Capacity Guard (`ClusterAdmissionPolicy`)**
   - Enforces global concurrent-run (`max_total_concurrent_runs`) and memory (`max_total_memory_bytes`) limits.
   - Under overload, sheds lower-tier traffic first via `pro_reserve_bps` and `enterprise_reserve_bps` to protect **`Enterprise > Pro > Free`** (`ClusterOverloaded`).
4. **RFC 8878 Zstd (`"QTA1"`) State Archive & Cross-Instance Restore**
   - `exportArchive` / `importArchive` / `inspectArchiveHeader` wrap a 36-byte `"QTA1"` dual FNV-1a self-verifying frame via `cap:pack`, losslessly restoring all tenant quota policies, suspension states, and UTC daily spend across hub instances.

## Quick Example

```cp
import {
    TenantQuotaHub,
    TenantTier,
    LeaseAcquireOptions,
} from "@cap/agent-tenant-quota";

let hub = TenantQuotaHub.init(alloc);
defer hub.deinit();

hub.registerTenant("tenant-acme", .Pro, null)?;
const lease = hub.acquireRunLease("tenant-acme", 1_700_000_000_000, LeaseAcquireOptions {})?;
defer {
    hub.releaseRunLease(lease.lease_id) catch {};
}

const snap = hub.getTenantSnapshot("tenant-acme", 1_700_000_000_100)?;
```

## Testing

```bash
cap test -m cap/test/testCapAgentTenantQuota.cp
```
