// Executable test suite for @cap/bom-rfq
// Verifies multi-zone BOM takeoff with wastage, tiered discounts + freight + tax + FX math,
// BOM revision diffing, multi-vendor RFQ comparison & ranking, RFC-4180 CSV & Showroom JSON
// round-trip export/import, and DebugAllocator 0-byte leaks.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    BomUnit,
    TakeoffKind,
    PriceTier,
    PricingRule,
    BomZone,
    BomItem,
    BomDocument,
    BomDiffKind,
    diffBom,
    calcLinearTakeoff,
    calcAreaTakeoff,
    calcVolumeTakeoff,
    RfqStatus,
    VendorInfo,
    RfqQuoteLine,
    RfqPackage,
    parseCsvRow,
} from "../src/index.cp";

err TestError {
    AssertionFailed,
}

fn assertTrue(cond: bool): TestError!void {
    if (!cond) return TestError.AssertionFailed;
}

fn assertNear(a: f64, b: f64, eps: f64): TestError!void {
    if (@abs(a - b) > eps) {
        std.debug.print("assertNear failed: a={d} b={d} diff={d}\n", .{ a, b, @abs(a - b) });
        return TestError.AssertionFailed;
    }
}

fn testTakeoffAndTieredPricing(alloc: std.mem.Allocator)! {
    // Area takeoff: 6.4m x 4.4m minus 1.16m2 column opening = 27.0 m2 + 10% wastage = 29.7 m2
    const floor_area = calcAreaTakeoff(6.4, 4.4, 1.16, 1000);
    assertNear(floor_area, 29.7, 1e-6)?;

    // Linear takeoff: 5.0m x 3 runs + 5% wastage = 15.75 m
    const trim_len = calcLinearTakeoff(5.0, 3.0, 500);
    assertNear(trim_len, 15.75, 1e-6)?;

    // Volume takeoff: 4.0m x 2.5m x 0.2m + 8% wastage = 2.16 m3
    const slab_vol = calcVolumeTakeoff(4.0, 2.5, 0.2, 800);
    assertNear(slab_vol, 2.16, 1e-6)?;

    // Multi-zone BOM with tiered volume discounts + 5% freight + 10% GST + FX
    let doc = BomDocument.init(alloc, "proj-66cameron", "66Cameron Italian Minimalist", 1)?;
    doc.setPricingRule(PricingRule{
        currency_code: "AUD",
        fx_rate_to_base: 0.66, // AUD -> USD
        tax_rate_bps: 1000,    // 10% GST
        freight_rate_bps: 500, // 5% freight
        freight_flat: 200.0,   // $200 flat delivery split across included items
        global_discount_bps: 0,
        default_wastage_bps: 500,
    })?;
    doc.addPriceTier(PriceTier{ min_qty: 10.0, discount_bps: 500 })?;  // 5% off for qty >= 10
    doc.addPriceTier(PriceTier{ min_qty: 25.0, discount_bps: 1000 })?; // 10% off for qty >= 25

    * = doc.addZone(BomZone{ id: "living_1f", name_zh: "1F 客厅", name_en: "1F Living", level: "1F", area_sqm: 38.0 })?;
    * = doc.addZone(BomZone{ id: "kitchen_1f", name_zh: "1F 餐厨", name_en: "1F Kitchen", level: "1F", area_sqm: 37.0 })?;

    // Item 1: 1 sofa @ $10,000, 0% wastage, no tier discount
    * = doc.addItem(BomItem{
        id: "FF-01",
        sku: "SOFA-IVORY-4S",
        zone_id: "living_1f",
        category: "Seating",
        name: "Minotti-Style \"Ivory\" Boucle Sofa, 4-Seater",
        dims: "3200 x 1080 x H740mm",
        material: "Belgian Boucle + Feather Cushion",
        unit: BomUnit.Set,
        takeoff_kind: TakeoffKind.Count,
        net_qty: 1.0,
        wastage_bps: 0,
        unit_price: 10000.0,
        alt_unit_price: 9800.0,
        included: true,
    })?;
    // Item 2: 30 m2 smoked oak SPC flooring + 10% wastage = 33 m2 -> hits 10% tier (>=25)!
    // Base = 33 * 100 = 3300, 10% tier discount = 330 -> net = 2970
    * = doc.addItem(BomItem{
        id: "FL-01",
        sku: "OAK-SPC-WIDE",
        zone_id: "living_1f",
        category: "Flooring",
        name: "Smoked Oak Wide-Plank SPC Flooring",
        dims: "1520 x 228 x 6.5mm",
        material: "Smoked Oak Acoustic SPC",
        unit: BomUnit.SquareMeter,
        takeoff_kind: TakeoffKind.Area,
        net_qty: 30.0,
        wastage_bps: 1000,
        unit_price: 100.0,
        alt_unit_price: 115.0,
        included: true,
    })?;
    // Item 3: Excluded optional item (must not affect totals)
    * = doc.addItem(BomItem{
        id: "FF-OPT",
        sku: "LAMP-OPT",
        zone_id: "kitchen_1f",
        category: "Lighting",
        name: "Optional Pendant Light",
        unit: BomUnit.Piece,
        net_qty: 2.0,
        unit_price: 800.0,
        included: false,
    })?;

    let sum = doc.calculateSummary(alloc)?;
    assertTrue(sum.total_items == 3)?;
    assertTrue(sum.included_items == 2)?;
    // Subtotal = 10000 + 3300 = 13300
    assertNear(sum.subtotal, 13300.0, 0.01)?;
    // Discount = 0 + 330 = 330
    assertNear(sum.discount_total, 330.0, 0.01)?;
    // Net = 10000 + 2970 = 12970
    assertNear(sum.net_before_freight_tax, 12970.0, 0.01)?;
    // Freight: line1 = 10000*0.05 + 100 = 600; line2 = 2970*0.05 + 100 = 248.50 -> total = 848.50
    assertNear(sum.freight_total, 848.50, 0.01)?;
    // Tax (10% of net + freight): line1 = 1060.0; line2 = 321.85 -> total = 1381.85
    assertNear(sum.tax_total, 1381.85, 0.01)?;
    // Grand total = 12970 + 848.50 + 1381.85 = 15200.35
    assertNear(sum.grand_total, 15200.35, 0.01)?;
    // Base currency total = 15200.35 * 0.66 = 10032.23
    assertNear(sum.base_currency_total, 10032.23, 0.02)?;

    // Zone & category rollups
    const z_liv = sum.findZoneRollup("living_1f");
    assertTrue(z_liv != null)?;
    if (zl := z_liv) {
        assertTrue(zl.included_count == 2)?;
        assertNear(zl.grand_total, 15200.35, 0.01)?;
    }
    const c_fl = sum.findCategoryRollup("Flooring");
    assertTrue(c_fl != null)?;
    if (cf := c_fl) {
        assertNear(cf.discount_total, 330.0, 0.01)?;
    }
}

fn testBomRevisionDiff(alloc: std.mem.Allocator)! {
    let rev1 = BomDocument.init(alloc, "p1", "Villa", 1)?;
    * = rev1.addItem(BomItem{ id: "A", name: "Sofa", net_qty: 1.0, unit_price: 5000.0, included: true })?;
    * = rev1.addItem(BomItem{ id: "B", name: "Table", net_qty: 1.0, unit_price: 2000.0, included: true })?;
    * = rev1.addItem(BomItem{ id: "C", name: "Chair", net_qty: 4.0, unit_price: 500.0, included: true })?;

    let rev2 = BomDocument.init(alloc, "p1", "Villa", 2)?;
    // A unchanged
    * = rev2.addItem(BomItem{ id: "A", name: "Sofa", net_qty: 1.0, unit_price: 5000.0, included: true })?;
    // B removed
    // C modified: qty 4 -> 6 (+1000)
    * = rev2.addItem(BomItem{ id: "C", name: "Chair", net_qty: 6.0, unit_price: 500.0, included: true })?;
    // D added: +1500
    * = rev2.addItem(BomItem{ id: "D", name: "Rug", net_qty: 1.0, unit_price: 1500.0, included: true })?;

    let diff = diffBom(alloc, &rev1, &rev2)?;
    assertTrue(diff.unchanged_count == 1)?;
    assertTrue(diff.removed_count == 1)?;
    assertTrue(diff.modified_count == 1)?;
    assertTrue(diff.added_count == 1)?;
    // Delta = -2000 (B) + 1000 (C) + 1500 (D) = +500
    assertNear(diff.total_cost_delta, 500.0, 0.01)?;
}

fn testRfqComparisonCsvAndJsonRoundTrip(alloc: std.mem.Allocator)! {
    let bom = BomDocument.init(alloc, "66cameron", "66Cameron Showroom", 2)?;
    * = bom.addZone(BomZone{ id: "living_1f", name_zh: "1F 客厅", name_en: "1F Living", level: "1F", area_sqm: 38.0 })?;
    * = bom.addItem(BomItem{
        id: "FF-01",
        sku: "SOFA-01",
        zone_id: "living_1f",
        category: "Seating",
        name: "Boucle Sofa, \"Minotti\" Edition",
        dims: "3200x1080mm",
        material: "Ivory Boucle",
        unit: BomUnit.Set,
        net_qty: 1.0,
        unit_price: 9800.0,
        alt_unit_price: 13800.0,
        included: true,
    })?;
    * = bom.addItem(BomItem{
        id: "FF-09",
        sku: "CHAIR-09",
        zone_id: "living_1f",
        category: "Seating",
        name: "Walnut Dining Chair",
        dims: "560x540mm",
        material: "Walnut + Chenille",
        unit: BomUnit.Piece,
        net_qty: 6.0,
        unit_price: 700.0,
        alt_unit_price: 980.0,
        included: true,
    })?;

    let rfq = RfqPackage.init(alloc, "RFQ-2027-001", "66Cameron Showroom", "2027-01-01", "2027-01-15")?;
    rfq.transitionStatus(RfqStatus.Issued)?;
    rfq.transitionStatus(RfqStatus.Quoting)?;

    * = rfq.addVendor(VendorInfo{
        id: "v_foshan",
        name: "Foshan Direct Atelier",
        region: "CN-GD",
        currency: "AUD",
        contact_email: "sales@foshan-atelier.example",
        rating_bps: 4800,
        default_lead_days: 35,
    })?;
    * = rfq.addVendor(VendorInfo{
        id: "v_sydney",
        name: "Sydney Coastal Showroom",
        region: "AU-NSW",
        currency: "AUD",
        contact_email: "trade@sydney-coastal.example",
        rating_bps: 4900,
        default_lead_days: 10,
    })?;

    // Foshan: cheaper landed total (6200+500 + 6*480+200 = 9780), slower lead time (35d avg)
    * = rfq.addQuoteLine(RfqQuoteLine{ vendor_id: "v_foshan", bom_item_id: "FF-01", quoted_unit_price: 6200.0, quoted_qty: 1.0, lead_time_days: 35, shipping_cost: 500.0, notes: "FOB Foshan" })?;
    * = rfq.addQuoteLine(RfqQuoteLine{ vendor_id: "v_foshan", bom_item_id: "FF-09", quoted_unit_price: 480.0, quoted_qty: 6.0, lead_time_days: 35, shipping_cost: 200.0, notes: "Flat pack" })?;

    // Sydney: higher landed total (9200+150 + 6*650+100 = 13350), faster lead time (9d avg)
    * = rfq.addQuoteLine(RfqQuoteLine{ vendor_id: "v_sydney", bom_item_id: "FF-01", quoted_unit_price: 9200.0, quoted_qty: 1.0, lead_time_days: 10, shipping_cost: 150.0, notes: "In stock" })?;
    * = rfq.addQuoteLine(RfqQuoteLine{ vendor_id: "v_sydney", bom_item_id: "FF-09", quoted_unit_price: 650.0, quoted_qty: 6.0, lead_time_days: 8, shipping_cost: 100.0, notes: "Local delivery" })?;

    rfq.transitionStatus(RfqStatus.Evaluated)?;
    let cmp = rfq.compareVendors(alloc, &bom)?;

    if (low := cmp.lowestCostVendorId()) {
        assertTrue(std.mem.eql(u8, low, "v_foshan"))?;
    } else return TestError.AssertionFailed;

    if (fast := cmp.bestLeadtimeVendorId()) {
        assertTrue(std.mem.eql(u8, fast, "v_sydney"))?;
    } else return TestError.AssertionFailed;

    assertNear(cmp.split_award_min_total, 9780.0, 0.01)?;
    rfq.awardVendor("v_foshan")?;
    assertTrue(rfq.status() == RfqStatus.Awarded)?;

    // RFC-4180 CSV export & parse round-trip on item containing comma + embedded quotes
    let bom_csv: OwnedBytes = rfq.exportBomCsv(alloc, &bom, false)?;
    const csv_bytes = bom_csv.asSlice();
    // Locate second line (first data row)
    let nl_pos: usize = 0;
    while (nl_pos < csv_bytes.len && csv_bytes[nl_pos] != '\n') : (nl_pos += 1) {}
    assertTrue(nl_pos + 1 < csv_bytes.len)?;
    let row_end = nl_pos + 1;
    while (row_end < csv_bytes.len && csv_bytes[row_end] != '\n') : (row_end += 1) {}
    let parsed_row = parseCsvRow(alloc, csv_bytes[nl_pos + 1 .. row_end])?;
    assertTrue(parsed_row.fieldCount() == 14)?;
    if (name_col := parsed_row.fieldAt(4)) {
        assertTrue(std.mem.eql(u8, name_col, "Boucle Sofa, \"Minotti\" Edition"))?;
    } else return TestError.AssertionFailed;

    // RFQ comparison CSV export
    let rfq_csv: OwnedBytes = rfq.exportRfqCsv(alloc, &bom)?;
    assertTrue(rfq_csv.length() > 100)?;

    // Showroom JSON export & import round-trip
    let showroom_json: OwnedBytes = rfq.exportShowroomJson(alloc, &bom)?;
    let bom_rt = BomDocument.init(alloc, "66cameron", "66Cameron Showroom", 1)?;
    let rfq_rt = RfqPackage.importShowroomJson(alloc, showroom_json.asSlice(), *bom_rt)?;

    assertTrue(bom_rt.revision == 2)?;
    assertTrue(bom_rt.zoneCount() == 1)?;
    assertTrue(bom_rt.itemCount() == 2)?;
    assertTrue(rfq_rt.vendorCount() == 2)?;
    assertTrue(rfq_rt.quoteCount() == 4)?;
    assertTrue(rfq_rt.status() == RfqStatus.Awarded)?;
    assertTrue(std.mem.eql(u8, rfq_rt.awardedVendorId(), "v_foshan"))?;
    if (it_rt := bom_rt.findItem("FF-01")) {
        assertTrue(std.mem.eql(u8, it_rt.name, "Boucle Sofa, \"Minotti\" Edition"))?;
    } else return TestError.AssertionFailed;
}

pub fn main()! {
    let gpa: std.heap.DebugAllocator(.{}) = .init;
    const alloc = gpa.allocator();
    {
        testTakeoffAndTieredPricing(alloc)?;
        testBomRevisionDiff(alloc)?;
        testRfqComparisonCsvAndJsonRoundTrip(alloc)?;
    }
    const leak_status = gpa.deinit();
    assertTrue(leak_status == .ok)?;
    std.debug.print("PASS @cap/bom-rfq: all takeoff, tiered pricing, diff, RFQ comparison, CSV/JSON & 0-leak tests passed!\n", .{});
}
