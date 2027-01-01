// @cap/bom-rfq — Bill-of-Materials takeoff, wastage & tiered bulk pricing/discount/tax/freight
// engine, zone/category rollups, and BOM revision diffing.
// Pure Safe CP, zero unsafe, zero FFI, Strict-RAII compliant.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

pub err BomError {
    OutOfMemory,
    NotFound,
    DuplicateId,
    InvalidQuantity,
    InvalidRate,
    InvalidTiers,
}

pub enum BomUnit {
    Piece,
    Set,
    LinearMeter,
    SquareMeter,
    CubicMeter,
    Kilogram,
    Lot,
}

pub fn bomUnitCode(unit: BomUnit): []const u8 {
    if (unit == BomUnit.Piece) return "pcs";
    if (unit == BomUnit.Set) return "set";
    if (unit == BomUnit.LinearMeter) return "m";
    if (unit == BomUnit.SquareMeter) return "m2";
    if (unit == BomUnit.CubicMeter) return "m3";
    if (unit == BomUnit.Kilogram) return "kg";
    return "lot";
}

pub fn parseBomUnit(raw: []const u8): BomUnit {
    if (std.mem.eql(u8, raw, "set")) return BomUnit.Set;
    if (std.mem.eql(u8, raw, "m")) return BomUnit.LinearMeter;
    if (std.mem.eql(u8, raw, "m2")) return BomUnit.SquareMeter;
    if (std.mem.eql(u8, raw, "m3")) return BomUnit.CubicMeter;
    if (std.mem.eql(u8, raw, "kg")) return BomUnit.Kilogram;
    if (std.mem.eql(u8, raw, "lot")) return BomUnit.Lot;
    return BomUnit.Piece;
}

pub enum TakeoffKind {
    Count,
    Linear,
    Area,
    Volume,
}

pub fn takeoffKindName(kind: TakeoffKind): []const u8 {
    if (kind == TakeoffKind.Linear) return "linear";
    if (kind == TakeoffKind.Area) return "area";
    if (kind == TakeoffKind.Volume) return "volume";
    return "count";
}

pub fn parseTakeoffKind(raw: []const u8): TakeoffKind {
    if (std.mem.eql(u8, raw, "linear")) return TakeoffKind.Linear;
    if (std.mem.eql(u8, raw, "area")) return TakeoffKind.Area;
    if (std.mem.eql(u8, raw, "volume")) return TakeoffKind.Volume;
    return TakeoffKind.Count;
}

pub struct StrSpan {
    pub start: u32 = 0;
    pub len: u32 = 0;
}

fn pushSlice(out: *OwnedBytes, data: []const u8): BomError!void {
    out.appendSlice(data) catch return BomError.OutOfMemory;
}

fn poolPush(pool: *OwnedBytes, text: []const u8): BomError!StrSpan {
    const start = pool.length() as u32;
    if (text.len > 0) pushSlice(pool, text)?;
    return StrSpan{ start: start, len: text.len as u32 };
}

fn poolSlice(buf: []const u8, span: StrSpan): []const u8 {
    if (span.len == 0) return "";
    const start = span.start as usize;
    const end = start + (span.len as usize);
    if (end > buf.len) return "";
    return buf[start..end];
}

// ============================================================================
// Takeoff, Wastage, Tiered Discount & Money Math Helpers
// ============================================================================

/// Rounds a monetary value to 2 decimal places (half away from zero).
pub fn roundMoney2(val: f64): f64 {
    if (std.math.isNan(val) || std.math.isInf(val)) return 0.0;
    return @round(val * 100.0) / 100.0;
}

/// Applies wastage factor in basis points (e.g. 1000 bps = +10% wastage).
pub fn applyWastage(net_qty: f64, wastage_bps: u32): f64 {
    if (net_qty <= 0.0) return 0.0;
    return net_qty * (1.0 + (wastage_bps as f64) / 10000.0);
}

/// Linear takeoff: length_m * runs with wastage factor.
pub fn calcLinearTakeoff(length_m: f64, runs: f64, wastage_bps: u32): f64 {
    const net = if (length_m > 0.0 && runs > 0.0) (length_m * runs) else 0.0;
    return applyWastage(net, wastage_bps);
}

/// Area takeoff: max(0, length_m * width_m - openings_sqm) with wastage factor.
pub fn calcAreaTakeoff(length_m: f64, width_m: f64, openings_sqm: f64, wastage_bps: u32): f64 {
    const gross = if (length_m > 0.0 && width_m > 0.0) (length_m * width_m) else 0.0;
    const ded = if (openings_sqm > 0.0) openings_sqm else 0.0;
    const net = if (gross > ded) (gross - ded) else 0.0;
    return applyWastage(net, wastage_bps);
}

/// Volume takeoff: length_m * width_m * height_m with wastage factor.
pub fn calcVolumeTakeoff(length_m: f64, width_m: f64, height_m: f64, wastage_bps: u32): f64 {
    const net = if (length_m > 0.0 && width_m > 0.0 && height_m > 0.0) (length_m * width_m * height_m) else 0.0;
    return applyWastage(net, wastage_bps);
}

pub struct PriceTier {
    pub min_qty: f64 = 0.0;
    pub discount_bps: u32 = 0;
    pub override_unit_price: f64? = null;
}

/// Validates monotonically increasing tier thresholds and returns the matching bulk discount bps.
pub fn resolveTierDiscountBps(qty: f64, tiers: []const PriceTier): BomError!u32 {
    let best_bps: u32 = 0;
    let prev_min: f64 = -1.0;
    let i: usize = 0;
    while (i < tiers.len) : (i += 1) {
        const t = tiers[i];
        if (t.min_qty < 0.0 || t.discount_bps > 10000) return BomError.InvalidTiers;
        if (i > 0 && t.min_qty <= prev_min) return BomError.InvalidTiers;
        prev_min = t.min_qty;
        if (qty >= t.min_qty) {
            best_bps = t.discount_bps;
        }
    }
    return best_bps;
}

/// Computes effective unit price after applying the highest matching `PriceTier` (override or discount_bps).
pub fn resolveTieredUnitPrice(base_unit_price: f64, qty: f64, tiers: []const PriceTier): BomError!f64 {
    if (base_unit_price < 0.0) return BomError.InvalidRate;
    let matched_idx: usize? = null;
    let prev_min: f64 = -1.0;
    let i: usize = 0;
    while (i < tiers.len) : (i += 1) {
        const t = tiers[i];
        if (t.min_qty < 0.0 || t.discount_bps > 10000) return BomError.InvalidTiers;
        if (i > 0 && t.min_qty <= prev_min) return BomError.InvalidTiers;
        prev_min = t.min_qty;
        if (qty >= t.min_qty) matched_idx = i;
    }
    if (idx := matched_idx) {
        const t = tiers[idx];
        if (ov := t.override_unit_price) {
            if (ov < 0.0) return BomError.InvalidTiers;
            return ov;
        }
        return base_unit_price * (1.0 - (t.discount_bps as f64) / 10000.0);
    }
    return base_unit_price;
}

// ============================================================================
// Domain Records: PricingRule, BomZone, BomItem, BomSummary
// ============================================================================

pub struct PricingRule {
    pub currency_code: []const u8 = "AUD";
    pub fx_rate_to_base: f64 = 1.0;
    pub tax_rate_bps: u32 = 1000;
    pub freight_rate_bps: u32 = 0;
    pub freight_flat: f64 = 0.0;
    pub global_discount_bps: u32 = 0;
    pub default_wastage_bps: u32 = 0;
}

pub struct BomZone {
    pub id: []const u8 = "";
    pub name_zh: []const u8 = "";
    pub name_en: []const u8 = "";
    pub level: []const u8 = "1F";
    pub area_sqm: f64 = 0.0;
}

pub struct BomItem {
    pub id: []const u8 = "";
    pub sku: []const u8 = "";
    pub zone_id: []const u8 = "";
    pub category: []const u8 = "FFE";
    pub name: []const u8 = "";
    pub dims: []const u8 = "";
    pub material: []const u8 = "";
    pub unit: BomUnit = BomUnit.Piece;
    pub takeoff_kind: TakeoffKind = TakeoffKind.Count;
    pub net_qty: f64 = 1.0;
    pub wastage_bps: u32 = 0;
    pub use_default_wastage: bool = false;
    pub unit_price: f64 = 0.0;
    pub alt_unit_price: f64 = 0.0;
    pub included: bool = true;
}

struct ZoneRecord {
    id_span: StrSpan = StrSpan{},
    name_zh_span: StrSpan = StrSpan{},
    name_en_span: StrSpan = StrSpan{},
    level_span: StrSpan = StrSpan{},
    area_sqm: f64 = 0.0,
}

struct ItemRecord {
    id_span: StrSpan = StrSpan{},
    sku_span: StrSpan = StrSpan{},
    zone_span: StrSpan = StrSpan{},
    cat_span: StrSpan = StrSpan{},
    name_span: StrSpan = StrSpan{},
    dims_span: StrSpan = StrSpan{},
    mat_span: StrSpan = StrSpan{},
    unit: BomUnit = BomUnit.Piece,
    takeoff_kind: TakeoffKind = TakeoffKind.Count,
    net_qty: f64 = 1.0,
    wastage_bps: u32 = 0,
    use_default_wastage: bool = false,
    unit_price: f64 = 0.0,
    alt_unit_price: f64 = 0.0,
    included: bool = true,
}

pub struct PricedLineItem {
    pub item_index: usize = 0;
    pub net_qty: f64 = 0.0;
    pub gross_qty: f64 = 0.0;
    pub unit_price: f64 = 0.0;
    pub tier_discount_bps: u32 = 0;
    pub effective_unit_price: f64 = 0.0;
    pub line_subtotal: f64 = 0.0;
    pub line_discount: f64 = 0.0;
    pub line_net: f64 = 0.0;
    pub line_freight: f64 = 0.0;
    pub line_tax: f64 = 0.0;
    pub line_total: f64 = 0.0;
    pub alt_total: f64 = 0.0;
    pub included: bool = true;
}

pub struct RollupBucket {
    pub key_span: StrSpan = StrSpan{},
    pub item_count: u32 = 0;
    pub included_count: u32 = 0;
    pub subtotal: f64 = 0.0;
    pub discount_total: f64 = 0.0;
    pub freight_total: f64 = 0.0;
    pub tax_total: f64 = 0.0;
    pub grand_total: f64 = 0.0;
    pub alt_total: f64 = 0.0;
}

pub struct BomSummary {
    strings: OwnedBytes,
    currency_span: StrSpan = StrSpan{},
    pub lines: ManagedVec<PricedLineItem>,
    pub by_zone: ManagedVec<RollupBucket>,
    pub by_category: ManagedVec<RollupBucket>,
    zone_map: ManagedStringMap<usize>,
    cat_map: ManagedStringMap<usize>,
    pub total_items: u32 = 0;
    pub included_items: u32 = 0;
    pub subtotal: f64 = 0.0;
    pub discount_total: f64 = 0.0;
    pub net_before_freight_tax: f64 = 0.0;
    pub freight_total: f64 = 0.0;
    pub tax_total: f64 = 0.0;
    pub grand_total: f64 = 0.0;
    pub alt_grand_total: f64 = 0.0;
    pub base_currency_total: f64 = 0.0;

    pub static fn init(alloc: std.mem.Allocator, currency_code: []const u8): BomError!BomSummary {
        let strings = OwnedBytes.init(alloc);
        const cur_span = poolPush(*strings, currency_code)?;
        return BomSummary{
            strings: move strings,
            currency_span: cur_span,
            lines: ManagedVec<PricedLineItem>.init(alloc),
            by_zone: ManagedVec<RollupBucket>.init(alloc),
            by_category: ManagedVec<RollupBucket>.init(alloc),
            zone_map: ManagedStringMap<usize>.init(alloc),
            cat_map: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub fn currencyCode(): []const u8 { return poolSlice(_.strings.asSlice(), _.currency_span); }

    pub fn zoneKeyAt(idx: usize): []const u8 {
        if (b := _.by_zone.get(idx)) return poolSlice(_.strings.asSlice(), b.key_span);
        return "";
    }

    pub fn categoryKeyAt(idx: usize): []const u8 {
        if (b := _.by_category.get(idx)) return poolSlice(_.strings.asSlice(), b.key_span);
        return "";
    }

    pub fn findZoneRollup(zone_id: []const u8): RollupBucket? {
        if (idx := _.zone_map.get(zone_id)) return _.by_zone.get(idx);
        return null;
    }

    pub fn findCategoryRollup(category: []const u8): RollupBucket? {
        if (idx := _.cat_map.get(category)) return _.by_category.get(idx);
        return null;
    }

    fn accumulateBucket(
        *_,
        is_zone: bool,
        key: []const u8,
        included: bool,
        sub: f64,
        disc: f64,
        frt: f64,
        tx: f64,
        tot: f64,
        alt: f64,
    ): BomError!void {
        const map_ptr = if (is_zone) *_.zone_map else *_.cat_map;
        const vec_ptr = if (is_zone) *_.by_zone else *_.by_category;
        let idx: usize = 0;
        if (existing := map_ptr.get(key)) {
            idx = existing;
        } else {
            idx = vec_ptr.length();
            const span = poolPush(*_.strings, key)?;
            vec_ptr.push(RollupBucket{ key_span: span }) catch return BomError.OutOfMemory;
            map_ptr.put(key, idx) catch return BomError.OutOfMemory;
        }
        let buckets = vec_ptr.asMutSlice();
        buckets[idx].item_count += 1;
        if (included) {
            buckets[idx].included_count += 1;
            buckets[idx].subtotal = roundMoney2(buckets[idx].subtotal + sub);
            buckets[idx].discount_total = roundMoney2(buckets[idx].discount_total + disc);
            buckets[idx].freight_total = roundMoney2(buckets[idx].freight_total + frt);
            buckets[idx].tax_total = roundMoney2(buckets[idx].tax_total + tx);
            buckets[idx].grand_total = roundMoney2(buckets[idx].grand_total + tot);
            buckets[idx].alt_total = roundMoney2(buckets[idx].alt_total + alt);
        }
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.lines.~init();
        _.by_zone.~init();
        _.by_category.~init();
        _.zone_map.~init();
        _.cat_map.~init();
    }
}

// ============================================================================
// BomDocument (Takeoff + Pricing Engine Container)
// ============================================================================

pub struct BomDocument {
    strings: OwnedBytes,
    project_id_span: StrSpan = StrSpan{},
    project_name_span: StrSpan = StrSpan{},
    currency_span: StrSpan = StrSpan{},
    pub revision: u32 = 1;
    pub fx_rate_to_base: f64 = 1.0;
    pub tax_rate_bps: u32 = 1000;
    pub freight_rate_bps: u32 = 0;
    pub freight_flat: f64 = 0.0;
    pub global_discount_bps: u32 = 0;
    pub default_wastage_bps: u32 = 0;
    zones: ManagedVec<ZoneRecord>,
    items: ManagedVec<ItemRecord>,
    tiers: ManagedVec<PriceTier>,
    zone_by_id: ManagedStringMap<usize>,
    item_by_id: ManagedStringMap<usize>,

    pub static fn init(
        alloc: std.mem.Allocator,
        project_id: []const u8,
        project_name: []const u8,
        revision: u32,
    ): BomError!BomDocument {
        let strings = OwnedBytes.init(alloc);
        const pid = poolPush(*strings, project_id)?;
        const pname = poolPush(*strings, project_name)?;
        const cur = poolPush(*strings, "AUD")?;
        return BomDocument{
            strings: move strings,
            project_id_span: pid,
            project_name_span: pname,
            currency_span: cur,
            revision: revision,
            zones: ManagedVec<ZoneRecord>.init(alloc),
            items: ManagedVec<ItemRecord>.init(alloc),
            tiers: ManagedVec<PriceTier>.init(alloc),
            zone_by_id: ManagedStringMap<usize>.init(alloc),
            item_by_id: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub fn projectId(): []const u8 { return poolSlice(_.strings.asSlice(), _.project_id_span); }
    pub fn projectName(): []const u8 { return poolSlice(_.strings.asSlice(), _.project_name_span); }
    pub fn currencyCode(): []const u8 { return poolSlice(_.strings.asSlice(), _.currency_span); }
    pub fn zoneCount(): usize { return _.zones.length(); }
    pub fn itemCount(): usize { return _.items.length(); }
    pub fn tierCount(): usize { return _.tiers.length(); }

    pub fn setPricingRule(*_, rule: PricingRule): BomError!void {
        if (rule.fx_rate_to_base <= 0.0 || rule.tax_rate_bps > 10000 || rule.freight_rate_bps > 10000 || rule.global_discount_bps > 10000 || rule.freight_flat < 0.0) {
            return BomError.InvalidRate;
        }
        _.currency_span = poolPush(*_.strings, if (rule.currency_code.len > 0) rule.currency_code else "AUD")?;
        _.fx_rate_to_base = rule.fx_rate_to_base;
        _.tax_rate_bps = rule.tax_rate_bps;
        _.freight_rate_bps = rule.freight_rate_bps;
        _.freight_flat = rule.freight_flat;
        _.global_discount_bps = rule.global_discount_bps;
        _.default_wastage_bps = rule.default_wastage_bps;
    }

    pub fn pricingRule(): PricingRule {
        return PricingRule{
            currency_code: _.currencyCode(),
            fx_rate_to_base: _.fx_rate_to_base,
            tax_rate_bps: _.tax_rate_bps,
            freight_rate_bps: _.freight_rate_bps,
            freight_flat: _.freight_flat,
            global_discount_bps: _.global_discount_bps,
            default_wastage_bps: _.default_wastage_bps,
        };
    }

    pub fn addPriceTier(*_, tier: PriceTier): BomError!void {
        if (tier.min_qty < 0.0 || tier.discount_bps > 10000) return BomError.InvalidTiers;
        if (ov := tier.override_unit_price) {
            if (ov < 0.0) return BomError.InvalidTiers;
        }
        const existing = _.tiers.asSlice();
        if (existing.len > 0 && tier.min_qty <= existing[existing.len - 1].min_qty) {
            return BomError.InvalidTiers;
        }
        _.tiers.push(tier) catch return BomError.OutOfMemory;
    }

    pub fn clearPriceTiers(*_) { _.tiers.clearRetainingCapacity(); }

    pub fn addZone(*_, zone: BomZone): BomError!usize {
        if (zone.id.len == 0) return BomError.NotFound;
        if (_.zone_by_id.contains(zone.id)) return BomError.DuplicateId;
        const rec = ZoneRecord{
            id_span: poolPush(*_.strings, zone.id)?,
            name_zh_span: poolPush(*_.strings, zone.name_zh)?,
            name_en_span: poolPush(*_.strings, zone.name_en)?,
            level_span: poolPush(*_.strings, zone.level)?,
            area_sqm: if (zone.area_sqm > 0.0) zone.area_sqm else 0.0,
        };
        const idx = _.zones.length();
        _.zones.push(rec) catch return BomError.OutOfMemory;
        _.zone_by_id.put(zone.id, idx) catch return BomError.OutOfMemory;
        return idx;
    }

    pub fn getZone(idx: usize): BomZone? {
        if (z := _.zones.get(idx)) {
            const buf = _.strings.asSlice();
            return BomZone{
                id: poolSlice(buf, z.id_span),
                name_zh: poolSlice(buf, z.name_zh_span),
                name_en: poolSlice(buf, z.name_en_span),
                level: poolSlice(buf, z.level_span),
                area_sqm: z.area_sqm,
            };
        }
        return null;
    }

    pub fn findZone(zone_id: []const u8): BomZone? {
        if (idx := _.zone_by_id.get(zone_id)) return _.getZone(idx);
        return null;
    }

    pub fn addItem(*_, item: BomItem): BomError!usize {
        if (item.id.len == 0) return BomError.NotFound;
        if (_.item_by_id.contains(item.id)) return BomError.DuplicateId;
        if (item.net_qty < 0.0) return BomError.InvalidQuantity;
        if (item.unit_price < 0.0 || item.alt_unit_price < 0.0) return BomError.InvalidRate;
        const rec = ItemRecord{
            id_span: poolPush(*_.strings, item.id)?,
            sku_span: poolPush(*_.strings, item.sku)?,
            zone_span: poolPush(*_.strings, item.zone_id)?,
            cat_span: poolPush(*_.strings, item.category)?,
            name_span: poolPush(*_.strings, item.name)?,
            dims_span: poolPush(*_.strings, item.dims)?,
            mat_span: poolPush(*_.strings, item.material)?,
            unit: item.unit,
            takeoff_kind: item.takeoff_kind,
            net_qty: item.net_qty,
            wastage_bps: item.wastage_bps,
            use_default_wastage: item.use_default_wastage,
            unit_price: item.unit_price,
            alt_unit_price: item.alt_unit_price,
            included: item.included,
        };
        const idx = _.items.length();
        _.items.push(rec) catch return BomError.OutOfMemory;
        _.item_by_id.put(item.id, idx) catch return BomError.OutOfMemory;
        return idx;
    }

    pub fn setItemIncluded(*_, item_id: []const u8, included: bool): bool {
        if (idx := _.item_by_id.get(item_id)) {
            let s = _.items.asMutSlice();
            s[idx].included = included;
            return true;
        }
        return false;
    }

    pub fn updateItemQtyAndPrice(*_, item_id: []const u8, new_net_qty: f64, new_unit_price: f64): BomError!void {
        if (new_net_qty < 0.0) return BomError.InvalidQuantity;
        if (new_unit_price < 0.0) return BomError.InvalidRate;
        const idx = _.item_by_id.get(item_id) orelse return BomError.NotFound;
        let s = _.items.asMutSlice();
        s[idx].net_qty = new_net_qty;
        s[idx].unit_price = new_unit_price;
    }

    pub fn getItem(idx: usize): BomItem? {
        if (r := _.items.get(idx)) {
            const buf = _.strings.asSlice();
            return BomItem{
                id: poolSlice(buf, r.id_span),
                sku: poolSlice(buf, r.sku_span),
                zone_id: poolSlice(buf, r.zone_span),
                category: poolSlice(buf, r.cat_span),
                name: poolSlice(buf, r.name_span),
                dims: poolSlice(buf, r.dims_span),
                material: poolSlice(buf, r.mat_span),
                unit: r.unit,
                takeoff_kind: r.takeoff_kind,
                net_qty: r.net_qty,
                wastage_bps: r.wastage_bps,
                use_default_wastage: r.use_default_wastage,
                unit_price: r.unit_price,
                alt_unit_price: r.alt_unit_price,
                included: r.included,
            };
        }
        return null;
    }

    pub fn findItem(item_id: []const u8): BomItem? {
        if (idx := _.item_by_id.get(item_id)) return _.getItem(idx);
        return null;
    }

    pub fn effectiveGrossQty(item: BomItem): f64 {
        const w_bps = if (item.use_default_wastage) _.default_wastage_bps else item.wastage_bps;
        return applyWastage(item.net_qty, w_bps);
    }

    /// Evaluates full BOM pricing with wastage, tiered bulk discounts, global discount,
    /// freight, tax, FX conversion, and zone/category rollups.
    pub fn calculateSummary(alloc: std.mem.Allocator): BomError!BomSummary {
        let sum = BomSummary.init(alloc, _.currencyCode())?;
        const recs = _.items.asSlice();
        const tier_slice = _.tiers.asSlice();
        const buf = _.strings.asSlice();

        sum.total_items = recs.len as u32;
        let included_count: u32 = 0;
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            if (recs[i].included) included_count += 1;
        }
        sum.included_items = included_count;

        const flat_freight_share = if (included_count > 0 && _.freight_flat > 0.0)
            (_.freight_flat / (included_count as f64))
        else
            0.0;

        let idx: usize = 0;
        while (idx < recs.len) : (idx += 1) {
            const r = recs[idx];
            const w_bps = if (r.use_default_wastage) _.default_wastage_bps else r.wastage_bps;
            const gross_qty = applyWastage(r.net_qty, w_bps);
            const tier_bps = resolveTierDiscountBps(gross_qty, tier_slice)?;
            const tiered_unit = resolveTieredUnitPrice(r.unit_price, gross_qty, tier_slice)?;
            const eff_unit = tiered_unit * (1.0 - (_.global_discount_bps as f64) / 10000.0);

            const line_sub = roundMoney2(gross_qty * r.unit_price);
            const line_net = roundMoney2(gross_qty * eff_unit);
            const line_disc = roundMoney2(if (line_sub > line_net) (line_sub - line_net) else 0.0);
            const line_frt = roundMoney2(line_net * ((_.freight_rate_bps as f64) / 10000.0) + (if (r.included) flat_freight_share else 0.0));
            const taxable = line_net + line_frt;
            const line_tax = roundMoney2(taxable * ((_.tax_rate_bps as f64) / 10000.0));
            const line_tot = roundMoney2(taxable + line_tax);
            const line_alt = roundMoney2(gross_qty * r.alt_unit_price);

            sum.lines.push(PricedLineItem{
                item_index: idx,
                net_qty: r.net_qty,
                gross_qty: gross_qty,
                unit_price: r.unit_price,
                tier_discount_bps: tier_bps,
                effective_unit_price: eff_unit,
                line_subtotal: line_sub,
                line_discount: line_disc,
                line_net: line_net,
                line_freight: line_frt,
                line_tax: line_tax,
                line_total: line_tot,
                alt_total: line_alt,
                included: r.included,
            }) catch return BomError.OutOfMemory;

            if (r.included) {
                sum.subtotal = roundMoney2(sum.subtotal + line_sub);
                sum.discount_total = roundMoney2(sum.discount_total + line_disc);
                sum.net_before_freight_tax = roundMoney2(sum.net_before_freight_tax + line_net);
                sum.freight_total = roundMoney2(sum.freight_total + line_frt);
                sum.tax_total = roundMoney2(sum.tax_total + line_tax);
                sum.grand_total = roundMoney2(sum.grand_total + line_tot);
                sum.alt_grand_total = roundMoney2(sum.alt_grand_total + line_alt);
            }

            const z_key = poolSlice(buf, r.zone_span);
            const c_key = poolSlice(buf, r.cat_span);
            sum.accumulateBucket(true, z_key, r.included, line_sub, line_disc, line_frt, line_tax, line_tot, line_alt)?;
            sum.accumulateBucket(false, c_key, r.included, line_sub, line_disc, line_frt, line_tax, line_tot, line_alt)?;
        }

        sum.base_currency_total = roundMoney2(sum.grand_total * _.fx_rate_to_base);
        return sum;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.zones.~init();
        _.items.~init();
        _.tiers.~init();
        _.zone_by_id.~init();
        _.item_by_id.~init();
    }
}

// ============================================================================
// BOM Revision Diffing (`diffBom`)
// ============================================================================

pub enum BomDiffKind {
    Added,
    Removed,
    Modified,
    Unchanged,
}

pub struct BomDiffEntry {
    pub item_id_span: StrSpan = StrSpan{},
    pub kind: BomDiffKind = BomDiffKind.Unchanged,
    pub old_qty: f64 = 0.0;
    pub new_qty: f64 = 0.0;
    pub old_unit_price: f64 = 0.0;
    pub new_unit_price: f64 = 0.0;
    pub old_included: bool = false;
    pub new_included: bool = false;
    pub cost_delta: f64 = 0.0;
}

pub struct BomDiff {
    strings: OwnedBytes,
    pub entries: ManagedVec<BomDiffEntry>,
    pub prev_revision: u32 = 0;
    pub next_revision: u32 = 0;
    pub added_count: u32 = 0;
    pub removed_count: u32 = 0;
    pub modified_count: u32 = 0;
    pub unchanged_count: u32 = 0;
    pub total_cost_delta: f64 = 0.0;

    pub static fn init(alloc: std.mem.Allocator, prev_rev: u32, next_rev: u32): BomDiff {
        return BomDiff{
            strings: OwnedBytes.init(alloc),
            entries: ManagedVec<BomDiffEntry>.init(alloc),
            prev_revision: prev_rev,
            next_revision: next_rev,
        };
    }

    pub fn itemIdAt(idx: usize): []const u8 {
        if (e := _.entries.get(idx)) return poolSlice(_.strings.asSlice(), e.item_id_span);
        return "";
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.entries.~init();
    }
}

/// Computes an item-by-item revision diff between `prev_doc` and `next_doc`.
pub fn diffBom(alloc: std.mem.Allocator, prev_doc: &BomDocument, next_doc: &BomDocument): BomError!BomDiff {
    let diff = BomDiff.init(alloc, prev_doc.revision, next_doc.revision);

    // 1. Walk items in prev_doc to detect Removed / Modified / Unchanged
    const prev_n = prev_doc.itemCount();
    let i: usize = 0;
    while (i < prev_n) : (i += 1) {
        if (old_it := prev_doc.getItem(i)) {
            const old_gross = prev_doc.effectiveGrossQty(old_it);
            const old_cost = if (old_it.included) roundMoney2(old_gross * old_it.unit_price) else 0.0;
            const span = poolPush(*diff.strings, old_it.id)?;

            if (new_it := next_doc.findItem(old_it.id)) {
                const new_gross = next_doc.effectiveGrossQty(new_it);
                const new_cost = if (new_it.included) roundMoney2(new_gross * new_it.unit_price) else 0.0;
                const delta = roundMoney2(new_cost - old_cost);
                const changed = @abs(old_it.net_qty - new_it.net_qty) > 1e-6 ||
                    @abs(old_it.unit_price - new_it.unit_price) > 1e-6 ||
                    old_it.wastage_bps != new_it.wastage_bps ||
                    old_it.included != new_it.included;
                const kind = if (changed) BomDiffKind.Modified else BomDiffKind.Unchanged;
                if (changed) {
                    diff.modified_count += 1;
                } else {
                    diff.unchanged_count += 1;
                }
                diff.total_cost_delta = roundMoney2(diff.total_cost_delta + delta);
                diff.entries.push(BomDiffEntry{
                    item_id_span: span,
                    kind: kind,
                    old_qty: old_it.net_qty,
                    new_qty: new_it.net_qty,
                    old_unit_price: old_it.unit_price,
                    new_unit_price: new_it.unit_price,
                    old_included: old_it.included,
                    new_included: new_it.included,
                    cost_delta: delta,
                }) catch return BomError.OutOfMemory;
            } else {
                const delta = roundMoney2(-old_cost);
                diff.removed_count += 1;
                diff.total_cost_delta = roundMoney2(diff.total_cost_delta + delta);
                diff.entries.push(BomDiffEntry{
                    item_id_span: span,
                    kind: BomDiffKind.Removed,
                    old_qty: old_it.net_qty,
                    new_qty: 0.0,
                    old_unit_price: old_it.unit_price,
                    new_unit_price: 0.0,
                    old_included: old_it.included,
                    new_included: false,
                    cost_delta: delta,
                }) catch return BomError.OutOfMemory;
            }
        }
    }

    // 2. Walk items in next_doc to detect Added items
    const next_n = next_doc.itemCount();
    let j: usize = 0;
    while (j < next_n) : (j += 1) {
        if (new_it := next_doc.getItem(j)) {
            if (prev_doc.findItem(new_it.id) == null) {
                const new_gross = next_doc.effectiveGrossQty(new_it);
                const new_cost = if (new_it.included) roundMoney2(new_gross * new_it.unit_price) else 0.0;
                const span = poolPush(*diff.strings, new_it.id)?;
                diff.added_count += 1;
                diff.total_cost_delta = roundMoney2(diff.total_cost_delta + new_cost);
                diff.entries.push(BomDiffEntry{
                    item_id_span: span,
                    kind: BomDiffKind.Added,
                    old_qty: 0.0,
                    new_qty: new_it.net_qty,
                    old_unit_price: 0.0,
                    new_unit_price: new_it.unit_price,
                    old_included: false,
                    new_included: new_it.included,
                    cost_delta: new_cost,
                }) catch return BomError.OutOfMemory;
            }
        }
    }

    return diff;
}
