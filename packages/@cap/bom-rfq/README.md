# `@cap/bom-rfq`

Pure Safe CP Bill-of-Materials (BOM) takeoff, tiered pricing/discount/tax/freight calculation, revision diffing, and multi-vendor Request-for-Quotation (RFQ) comparison & RFC-4180 CSV / Showroom JSON export.

## Highlights

- **Strict-RAII & Pure Safe CP**: Zero `unsafe`, zero FFI, zero raw allocator calls, deterministic `~init()` cleanup via `cap:col` (`OwnedBytes`, `ManagedVec`, `ManagedStringMap`).
- **BOM Takeoff & Pricing Engine** (`src/pricing.cp`):
  - `BomUnit`, `TakeoffKind`, `BomZone`, `BomItem`, `PricingRule`, `PriceTier`, `BomDocument`, `BomSummary`.
  - Linear, area (net of openings), and volume takeoff helpers with configurable wastage factor (`wastage_bps`).
  - Tiered bulk volume discounts (percentage bps or override unit price), project-level discount, freight (percentage + flat), tax (GST/VAT bps), dual-currency comparison (`unit_price` + `alt_unit_price`), and FX base-currency conversion.
  - Zone-level and category-level financial rollups plus `diffBom` revision diffing (`Added`, `Removed`, `Modified`, `Unchanged`, `total_cost_delta`).
- **Multi-Vendor RFQ & Export** (`src/rfq.cp`):
  - `RfqStatus` state machine (`Draft -> Issued -> Quoting -> Evaluated -> Awarded | Cancelled`), `VendorInfo`, `RfqQuoteLine`, `RfqPackage`, `RfqComparison`.
  - Multi-vendor scoring & ranking by landed cost, lead time, quote completeness, weighted composite score, and optimal split-award minimum.
  - RFC-4180 compliant CSV export (`exportBomCsv`, `exportRfqCsv`) with `parseCsvRow` round-trip support, plus structured Showroom Studio JSON export/import (`exportShowroomJson`, `importShowroomJson`).

## Quick Verification

```bash
/root/.cap/bin/cpc brief --strict-raii packages/@cap/bom-rfq/src/*.cp
/root/.cap/bin/cap run packages/@cap/bom-rfq/test/testBomRfq.cp
```
