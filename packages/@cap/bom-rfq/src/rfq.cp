// @cap/bom-rfq — Multi-vendor RFQ workflow, vendor comparison & ranking,
// RFC-4180 CSV export/parse, and Showroom Studio JSON export/import.
// Pure Safe CP, zero unsafe, zero FFI, Strict-RAII compliant.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import {
    BomError,
    BomUnit,
    bomUnitCode,
    parseBomUnit,
    TakeoffKind,
    takeoffKindName,
    parseTakeoffKind,
    StrSpan,
    roundMoney2,
    PricingRule,
    BomZone,
    BomItem,
    BomDocument,
} from "./pricing.cp";

pub err RfqError {
    OutOfMemory,
    NotFound,
    DuplicateId,
    InvalidTransition,
    InvalidCsv,
    InvalidJson,
    InvalidQuote,
}

pub enum RfqStatus {
    Draft,
    Issued,
    Quoting,
    Evaluated,
    Awarded,
    Cancelled,
}

pub fn rfqStatusName(st: RfqStatus): []const u8 {
    if (st == RfqStatus.Draft) return "draft";
    if (st == RfqStatus.Issued) return "issued";
    if (st == RfqStatus.Quoting) return "quoting";
    if (st == RfqStatus.Evaluated) return "evaluated";
    if (st == RfqStatus.Awarded) return "awarded";
    return "cancelled";
}

pub fn parseRfqStatus(raw: []const u8): RfqStatus {
    if (std.mem.eql(u8, raw, "issued")) return RfqStatus.Issued;
    if (std.mem.eql(u8, raw, "quoting")) return RfqStatus.Quoting;
    if (std.mem.eql(u8, raw, "evaluated")) return RfqStatus.Evaluated;
    if (std.mem.eql(u8, raw, "awarded")) return RfqStatus.Awarded;
    if (std.mem.eql(u8, raw, "cancelled")) return RfqStatus.Cancelled;
    return RfqStatus.Draft;
}

pub fn canTransitionRfqStatus(cur: RfqStatus, next: RfqStatus): bool {
    if (cur == next) return true;
    if (cur == RfqStatus.Cancelled || cur == RfqStatus.Awarded) return false;
    if (next == RfqStatus.Cancelled) return true;
    if (cur == RfqStatus.Draft) return next == RfqStatus.Issued;
    if (cur == RfqStatus.Issued) return next == RfqStatus.Quoting || next == RfqStatus.Evaluated;
    if (cur == RfqStatus.Quoting) return next == RfqStatus.Evaluated;
    if (cur == RfqStatus.Evaluated) return next == RfqStatus.Awarded || next == RfqStatus.Quoting;
    return false;
}

fn pushSlice(out: *OwnedBytes, data: []const u8): RfqError!void {
    out.appendSlice(data) catch return RfqError.OutOfMemory;
}

fn pushByte(out: *OwnedBytes, b: u8): RfqError!void {
    out.appendByte(b) catch return RfqError.OutOfMemory;
}

fn poolPush(pool: *OwnedBytes, text: []const u8): RfqError!StrSpan {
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

fn appendF64Fixed2(out: *OwnedBytes, val: f64): RfqError!void {
    if (std.math.isNan(val) || std.math.isInf(val)) {
        pushSlice(out, "0.00")?;
        return;
    }
    let tmp: [64]u8 = undefined;
    const s = std.fmt.bufPrint(tmp[0..], "{d:.2}", .{val}) catch return RfqError.OutOfMemory;
    pushSlice(out, s)?;
}

fn appendU32(out: *OwnedBytes, val: u32): RfqError!void {
    let tmp: [32]u8 = undefined;
    const s = std.fmt.bufPrint(tmp[0..], "{d}", .{val}) catch return RfqError.OutOfMemory;
    pushSlice(out, s)?;
}

fn appendJsonStr(out: *OwnedBytes, s: []const u8): RfqError!void {
    pushByte(out, '"')?;
    let i: usize = 0;
    while (i < s.len) : (i += 1) {
        const ch = s[i];
        if (ch == '"') { pushSlice(out, "\\\"")?; }
        else if (ch == '\\') { pushSlice(out, "\\\\")?; }
        else if (ch == '\n') { pushSlice(out, "\\n")?; }
        else if (ch == '\r') { pushSlice(out, "\\r")?; }
        else if (ch == '\t') { pushSlice(out, "\\t")?; }
        else if (ch < 0x20) {
            let esc: [6]u8 = undefined;
            const rendered = std.fmt.bufPrint(esc[0..], "\\u{x:0>4}", .{ch}) catch return RfqError.OutOfMemory;
            pushSlice(out, rendered)?;
        } else { pushByte(out, ch)?; }
    }
    pushByte(out, '"')?;
}

// ============================================================================
// RFC-4180 CSV Escaping & Parsing
// ============================================================================

/// Writes a single RFC-4180 CSV field, quoting and doubling internal quotes whenever needed.
pub fn escapeCsvField(out: *OwnedBytes, field: []const u8): RfqError!void {
    let needs_quote = false;
    let i: usize = 0;
    while (i < field.len) : (i += 1) {
        const c = field[i];
        if (c == ',' || c == '"' || c == '\n' || c == '\r') {
            needs_quote = true;
            break;
        }
    }
    if (!needs_quote) {
        pushSlice(out, field)?;
        return;
    }
    pushByte(out, '"')?;
    let j: usize = 0;
    while (j < field.len) : (j += 1) {
        if (field[j] == '"') {
            pushSlice(out, "\"\"")?;
        } else {
            pushByte(out, field[j])?;
        }
    }
    pushByte(out, '"')?;
}

pub struct CsvRow {
    buf: OwnedBytes,
    spans: ManagedVec<StrSpan>,

    pub fn fieldCount(): usize { return _.spans.length(); }

    pub fn fieldAt(idx: usize): ([]const u8)? {
        if (sp := _.spans.get(idx)) return poolSlice(_.buf.asSlice(), sp);
        return null;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.buf.~init();
        _.spans.~init();
    }
}

/// Parses a single RFC-4180 CSV record line (handles quoted fields, embedded commas, and `""` escapes).
pub fn parseCsvRow(alloc: std.mem.Allocator, line: []const u8): RfqError!CsvRow {
    let end = line.len;
    while (end > 0 && (line[end - 1] == '\r' || line[end - 1] == '\n')) {
        end -= 1;
    }
    const trimmed = line[0..end];
    if (trimmed.len == 0) {
        return CsvRow{ buf: OwnedBytes.init(alloc), spans: ManagedVec<StrSpan>.init(alloc) };
    }

    let buf = OwnedBytes.init(alloc);
    let spans = ManagedVec<StrSpan>.init(alloc);
    let pos: usize = 0;
    while (true) {
        const start_out = buf.length() as u32;
        if (pos < trimmed.len && trimmed[pos] == '"') {
            pos += 1;
            let closed = false;
            while (pos < trimmed.len) {
                const c = trimmed[pos];
                pos += 1;
                if (c == '"') {
                    if (pos < trimmed.len && trimmed[pos] == '"') {
                        pushByte(*buf, '"')?;
                        pos += 1;
                    } else {
                        closed = true;
                        break;
                    }
                } else {
                    pushByte(*buf, c)?;
                }
            }
            if (!closed) return RfqError.InvalidCsv;
            while (pos < trimmed.len && trimmed[pos] != ',') {
                if (trimmed[pos] != ' ' && trimmed[pos] != '\t') return RfqError.InvalidCsv;
                pos += 1;
            }
        } else {
            while (pos < trimmed.len && trimmed[pos] != ',') {
                pushByte(*buf, trimmed[pos])?;
                pos += 1;
            }
        }
        const field_len = (buf.length() as u32) - start_out;
        spans.push(StrSpan{ start: start_out, len: field_len }) catch return RfqError.OutOfMemory;
        if (pos >= trimmed.len) break;
        pos += 1; // skip ','
    }
    return CsvRow{ buf: move buf, spans: move spans };
}

// ============================================================================
// Self-Contained JSON Cursor for Showroom Studio Schema Import
// ============================================================================

struct JsonCursor {
    src: []const u8;
    pos: usize = 0;

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { _.pos += 1; } else break;
        }
    }

    fn peek(*_): u8? {
        _.skipWs();
        if (_.pos >= _.src.len) return null;
        return _.src[_.pos];
    }

    fn expectByte(*_, b: u8): RfqError!void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != b) return RfqError.InvalidJson;
        _.pos += 1;
    }

    fn parseString(*_, out: *OwnedBytes): RfqError!void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return RfqError.InvalidJson;
        _.pos += 1;
        out.clear();
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return;
            if (c == '\\') {
                if (_.pos >= _.src.len) return RfqError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"' || esc == '\\' || esc == '/') { pushByte(out, esc)?; }
                else if (esc == 'n') { pushByte(out, '\n')?; }
                else if (esc == 'r') { pushByte(out, '\r')?; }
                else if (esc == 't') { pushByte(out, '\t')?; }
                else if (esc == 'b') { pushByte(out, 0x08)?; }
                else if (esc == 'f') { pushByte(out, 0x0c)?; }
                else if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) return RfqError.InvalidJson;
                    const cp = std.fmt.parseInt(u21, _.src[_.pos .. _.pos + 4], 16) catch return RfqError.InvalidJson;
                    _.pos += 4;
                    let u8b: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, u8b[0..]) catch return RfqError.InvalidJson;
                    pushSlice(out, u8b[0..n])?;
                } else return RfqError.InvalidJson;
            } else pushByte(out, c)?;
        }
        return RfqError.InvalidJson;
    }

    fn parseNumber(*_): RfqError!f64 {
        _.skipWs();
        const start = _.pos;
        if (_.pos < _.src.len && (_.src[_.pos] == '-' || _.src[_.pos] == '+')) _.pos += 1;
        let has_digit = false;
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if ((c >= '0' && c <= '9') || c == '.' || c == 'e' || c == 'E' || c == '+' || c == '-') {
                if (c >= '0' && c <= '9') has_digit = true;
                _.pos += 1;
            } else break;
        }
        if (!has_digit) return RfqError.InvalidJson;
        return std.fmt.parseFloat(f64, _.src[start.._.pos]) catch return RfqError.InvalidJson;
    }

    fn parseBool(*_): RfqError!bool {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) {
            _.pos += 4;
            return true;
        }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) {
            _.pos += 5;
            return false;
        }
        return RfqError.InvalidJson;
    }

    fn skipValue(*_, scratch: *OwnedBytes): RfqError!void {
        const ch = _.peek() orelse return RfqError.InvalidJson;
        if (ch == '"') { _.parseString(scratch)?; return; }
        if (ch == '{') {
            _.pos += 1;
            if (_.peek() == '}') { _.pos += 1; return; }
            while (true) {
                _.parseString(scratch)?;
                _.expectByte(':')?;
                _.skipValue(scratch)?;
                const next = _.peek() orelse return RfqError.InvalidJson;
                if (next == ',') { _.pos += 1; } else if (next == '}') { _.pos += 1; return; } else return RfqError.InvalidJson;
            }
        }
        if (ch == '[') {
            _.pos += 1;
            if (_.peek() == ']') { _.pos += 1; return; }
            while (true) {
                _.skipValue(scratch)?;
                const next = _.peek() orelse return RfqError.InvalidJson;
                if (next == ',') { _.pos += 1; } else if (next == ']') { _.pos += 1; return; } else return RfqError.InvalidJson;
            }
        }
        if (ch == 't' || ch == 'f') { * = _.parseBool()?; return; }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) {
                _.pos += 4;
                return;
            }
            return RfqError.InvalidJson;
        }
        * = _.parseNumber()?;
    }
}

// ============================================================================
// Vendor, Quote & Comparison Data Models
// ============================================================================

pub struct VendorInfo {
    pub id: []const u8 = "";
    pub name: []const u8 = "";
    pub region: []const u8 = "";
    pub currency: []const u8 = "AUD";
    pub contact_email: []const u8 = "";
    pub rating_bps: u32 = 4500;
    pub default_lead_days: u32 = 21;
}

pub struct RfqQuoteLine {
    pub vendor_id: []const u8 = "";
    pub bom_item_id: []const u8 = "";
    pub quoted_unit_price: f64 = 0.0;
    pub quoted_qty: f64 = 1.0;
    pub moq: f64 = 1.0;
    pub lead_time_days: u32 = 21;
    pub shipping_cost: f64 = 0.0;
    pub notes: []const u8 = "";
    pub available: bool = true;
}

struct VendorRecord {
    id_span: StrSpan = StrSpan{},
    name_span: StrSpan = StrSpan{},
    region_span: StrSpan = StrSpan{},
    currency_span: StrSpan = StrSpan{},
    email_span: StrSpan = StrSpan{},
    rating_bps: u32 = 4500,
    default_lead_days: u32 = 21,
}

struct QuoteRecord {
    vendor_span: StrSpan = StrSpan{},
    item_span: StrSpan = StrSpan{},
    quoted_unit_price: f64 = 0.0,
    quoted_qty: f64 = 1.0,
    moq: f64 = 1.0,
    lead_time_days: u32 = 21,
    shipping_cost: f64 = 0.0,
    notes_span: StrSpan = StrSpan{},
    available: bool = true,
}

pub struct VendorScore {
    pub vendor_id_span: StrSpan = StrSpan{},
    pub vendor_name_span: StrSpan = StrSpan{},
    pub quoted_items: u32 = 0;
    pub missing_items: u32 = 0;
    pub completeness_ratio: f64 = 0.0;
    pub total_cost: f64 = 0.0;
    pub total_shipping: f64 = 0.0;
    pub landed_total: f64 = 0.0;
    pub avg_lead_days: f64 = 0.0;
    pub max_lead_days: u32 = 0;
    pub cost_rank: u32 = 0;
    pub leadtime_rank: u32 = 0;
    pub composite_score: f64 = 0.0;
}

pub struct ItemBestQuote {
    pub bom_item_id_span: StrSpan = StrSpan{},
    pub lowest_cost_vendor_span: StrSpan = StrSpan{},
    pub lowest_unit_price: f64 = 0.0;
    pub fastest_vendor_span: StrSpan = StrSpan{},
    pub fastest_lead_days: u32 = 0;
    pub quote_count: u32 = 0;
}

pub struct RfqComparison {
    strings: OwnedBytes,
    pub vendor_scores: ManagedVec<VendorScore>,
    pub item_bests: ManagedVec<ItemBestQuote>,
    item_best_map: ManagedStringMap<usize>,
    pub lowest_cost_vendor_idx: usize? = null,
    pub best_leadtime_vendor_idx: usize? = null,
    pub recommended_vendor_idx: usize? = null,
    pub split_award_min_total: f64 = 0.0;

    pub static fn init(alloc: std.mem.Allocator): RfqComparison {
        return RfqComparison{
            strings: OwnedBytes.init(alloc),
            vendor_scores: ManagedVec<VendorScore>.init(alloc),
            item_bests: ManagedVec<ItemBestQuote>.init(alloc),
            item_best_map: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub fn vendorIdAt(idx: usize): ([]const u8)? { if (vs := _.vendor_scores.get(idx)) return poolSlice(_.strings.asSlice(), vs.vendor_id_span); return null; }
    pub fn vendorNameAt(idx: usize): ([]const u8)? { if (vs := _.vendor_scores.get(idx)) return poolSlice(_.strings.asSlice(), vs.vendor_name_span); return null; }
    pub fn lowestCostVendorId(): ([]const u8)? { if (idx := _.lowest_cost_vendor_idx) return _.vendorIdAt(idx); return null; }
    pub fn bestLeadtimeVendorId(): ([]const u8)? { if (idx := _.best_leadtime_vendor_idx) return _.vendorIdAt(idx); return null; }
    pub fn recommendedVendorId(): ([]const u8)? { if (idx := _.recommended_vendor_idx) return _.vendorIdAt(idx); return null; }
    pub fn bestQuoteForItem(bom_item_id: []const u8): ItemBestQuote? { if (idx := _.item_best_map.get(bom_item_id)) return _.item_bests.get(idx); return null; }
    pub fn lowestVendorForBest(best: ItemBestQuote): []const u8 { return poolSlice(_.strings.asSlice(), best.lowest_cost_vendor_span); }
    pub fn fastestVendorForBest(best: ItemBestQuote): []const u8 { return poolSlice(_.strings.asSlice(), best.fastest_vendor_span); }
    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.vendor_scores.~init();
        _.item_bests.~init();
        _.item_best_map.~init();
    }
}

// ============================================================================
// RfqPackage: Workflow, Comparison, CSV Export & Showroom JSON Sync
// ============================================================================

pub struct RfqPackage {
    strings: OwnedBytes,
    rfq_id_span: StrSpan = StrSpan{},
    project_name_span: StrSpan = StrSpan{},
    created_iso_span: StrSpan = StrSpan{},
    due_iso_span: StrSpan = StrSpan{},
    awarded_vendor_span: StrSpan = StrSpan{},
    cur_status: RfqStatus = RfqStatus.Draft,
    vendors: ManagedVec<VendorRecord>,
    quotes: ManagedVec<QuoteRecord>,
    vendor_by_id: ManagedStringMap<usize>,

    pub static fn init(
        alloc: std.mem.Allocator,
        rfq_id: []const u8,
        project_name: []const u8,
        created_iso: []const u8,
        due_iso: []const u8,
    ): RfqError!RfqPackage {
        let strings = OwnedBytes.init(alloc);
        const rid = poolPush(*strings, rfq_id)?;
        const pn = poolPush(*strings, project_name)?;
        const ci = poolPush(*strings, created_iso)?;
        const di = poolPush(*strings, due_iso)?;
        return RfqPackage{
            strings: move strings,
            rfq_id_span: rid,
            project_name_span: pn,
            created_iso_span: ci,
            due_iso_span: di,
            vendors: ManagedVec<VendorRecord>.init(alloc),
            quotes: ManagedVec<QuoteRecord>.init(alloc),
            vendor_by_id: ManagedStringMap<usize>.init(alloc),
        };
    }

    pub fn rfqId(): []const u8 { return poolSlice(_.strings.asSlice(), _.rfq_id_span); }
    pub fn projectName(): []const u8 { return poolSlice(_.strings.asSlice(), _.project_name_span); }
    pub fn createdIso(): []const u8 { return poolSlice(_.strings.asSlice(), _.created_iso_span); }
    pub fn dueIso(): []const u8 { return poolSlice(_.strings.asSlice(), _.due_iso_span); }
    pub fn status(): RfqStatus { return _.cur_status; }
    pub fn awardedVendorId(): []const u8 { return poolSlice(_.strings.asSlice(), _.awarded_vendor_span); }
    pub fn vendorCount(): usize { return _.vendors.length(); }
    pub fn quoteCount(): usize { return _.quotes.length(); }

    pub fn transitionStatus(*_, next: RfqStatus): RfqError!void {
        if (!canTransitionRfqStatus(_.cur_status, next)) return RfqError.InvalidTransition;
        _.cur_status = next;
    }

    pub fn addVendor(*_, vendor: VendorInfo): RfqError!usize {
        if (vendor.id.len == 0) return RfqError.NotFound;
        if (_.vendor_by_id.contains(vendor.id)) return RfqError.DuplicateId;
        const rec = VendorRecord{
            id_span: poolPush(*_.strings, vendor.id)?,
            name_span: poolPush(*_.strings, vendor.name)?,
            region_span: poolPush(*_.strings, vendor.region)?,
            currency_span: poolPush(*_.strings, vendor.currency)?,
            email_span: poolPush(*_.strings, vendor.contact_email)?,
            rating_bps: vendor.rating_bps,
            default_lead_days: vendor.default_lead_days,
        };
        const idx = _.vendors.length();
        _.vendors.push(rec) catch return RfqError.OutOfMemory;
        _.vendor_by_id.put(vendor.id, idx) catch return RfqError.OutOfMemory;
        return idx;
    }

    pub fn getVendor(idx: usize): VendorInfo? {
        if (v := _.vendors.get(idx)) {
            const buf = _.strings.asSlice();
            return VendorInfo{
                id: poolSlice(buf, v.id_span),
                name: poolSlice(buf, v.name_span),
                region: poolSlice(buf, v.region_span),
                currency: poolSlice(buf, v.currency_span),
                contact_email: poolSlice(buf, v.email_span),
                rating_bps: v.rating_bps,
                default_lead_days: v.default_lead_days,
            };
        }
        return null;
    }

    pub fn findVendor(vendor_id: []const u8): VendorInfo? {
        if (idx := _.vendor_by_id.get(vendor_id)) return _.getVendor(idx);
        return null;
    }

    pub fn addQuoteLine(*_, line: RfqQuoteLine): RfqError!usize {
        if (!_.vendor_by_id.contains(line.vendor_id)) return RfqError.NotFound;
        if (line.quoted_unit_price < 0.0 || line.quoted_qty < 0.0 || line.shipping_cost < 0.0) {
            return RfqError.InvalidQuote;
        }
        const rec = QuoteRecord{
            vendor_span: poolPush(*_.strings, line.vendor_id)?,
            item_span: poolPush(*_.strings, line.bom_item_id)?,
            quoted_unit_price: line.quoted_unit_price,
            quoted_qty: line.quoted_qty,
            moq: line.moq,
            lead_time_days: line.lead_time_days,
            shipping_cost: line.shipping_cost,
            notes_span: poolPush(*_.strings, line.notes)?,
            available: line.available,
        };
        const idx = _.quotes.length();
        _.quotes.push(rec) catch return RfqError.OutOfMemory;
        return idx;
    }

    pub fn getQuoteLine(idx: usize): RfqQuoteLine? {
        if (q := _.quotes.get(idx)) {
            const buf = _.strings.asSlice();
            return RfqQuoteLine{
                vendor_id: poolSlice(buf, q.vendor_span),
                bom_item_id: poolSlice(buf, q.item_span),
                quoted_unit_price: q.quoted_unit_price,
                quoted_qty: q.quoted_qty,
                moq: q.moq,
                lead_time_days: q.lead_time_days,
                shipping_cost: q.shipping_cost,
                notes: poolSlice(buf, q.notes_span),
                available: q.available,
            };
        }
        return null;
    }

    pub fn awardVendor(*_, vendor_id: []const u8): RfqError!void {
        if (!_.vendor_by_id.contains(vendor_id)) return RfqError.NotFound;
        _.transitionStatus(RfqStatus.Awarded)?;
        _.awarded_vendor_span = poolPush(*_.strings, vendor_id)?;
    }

    /// Evaluates and ranks all vendors against included BOM items by landed cost, lead time,
    /// completeness, and weighted composite score, plus optimal per-item split-award total.
    pub fn compareVendors(alloc: std.mem.Allocator, bom: &BomDocument): RfqError!RfqComparison {
        let cmp = RfqComparison.init(alloc);
        const buf = _.strings.asSlice();
        const v_list = _.vendors.asSlice();
        const q_list = _.quotes.asSlice();

        // Count included BOM items
        let included_bom_count: u32 = 0;
        let b_idx: usize = 0;
        while (b_idx < bom.itemCount()) : (b_idx += 1) {
            if (it := bom.getItem(b_idx)) {
                if (it.included) included_bom_count += 1;
            }
        }

        // Per-item best quote & split-award minimum
        let split_min: f64 = 0.0;
        let bi: usize = 0;
        while (bi < bom.itemCount()) : (bi += 1) {
            const it = bom.getItem(bi) orelse continue;
            if (!it.included) continue;
            const req_qty = bom.effectiveGrossQty(it);
            let min_unit: f64 = 1e18;
            let min_landed: f64 = 1e18;
            let min_cost_vendor: []const u8 = "";
            let min_lead: u32 = 0xFFFFFFFF;
            let fast_vendor: []const u8 = "";
            let qcount: u32 = 0;

            let qi: usize = 0;
            while (qi < q_list.len) : (qi += 1) {
                const q = q_list[qi];
                if (!q.available) continue;
                const q_item = poolSlice(buf, q.item_span);
                if (!std.mem.eql(u8, q_item, it.id)) continue;
                const q_vid = poolSlice(buf, q.vendor_span);
                qcount += 1;
                const eff_qty = if (q.quoted_qty > 0.0) q.quoted_qty else req_qty;
                const landed = roundMoney2(q.quoted_unit_price * eff_qty + q.shipping_cost);
                if (q.quoted_unit_price < min_unit) {
                    min_unit = q.quoted_unit_price;
                    min_cost_vendor = q_vid;
                }
                if (landed < min_landed) min_landed = landed;
                if (q.lead_time_days < min_lead) {
                    min_lead = q.lead_time_days;
                    fast_vendor = q_vid;
                }
            }
            if (qcount > 0) {
                split_min = roundMoney2(split_min + min_landed);
                const idx_b = cmp.item_bests.length();
                cmp.item_bests.push(ItemBestQuote{
                    bom_item_id_span: poolPush(*cmp.strings, it.id)?,
                    lowest_cost_vendor_span: poolPush(*cmp.strings, min_cost_vendor)?,
                    lowest_unit_price: min_unit,
                    fastest_vendor_span: poolPush(*cmp.strings, fast_vendor)?,
                    fastest_lead_days: min_lead,
                    quote_count: qcount,
                }) catch return RfqError.OutOfMemory;
                cmp.item_best_map.put(it.id, idx_b) catch return RfqError.OutOfMemory;
            }
        }
        cmp.split_award_min_total = split_min;

        // Per-vendor totals & lead time aggregation
        let min_landed_all: f64 = 1e18;
        let min_avg_lead_all: f64 = 1e18;
        let vi: usize = 0;
        while (vi < v_list.len) : (vi += 1) {
            const v = v_list[vi];
            const vid = poolSlice(buf, v.id_span);
            const vname = poolSlice(buf, v.name_span);

            let quoted: u32 = 0;
            let cost_sum: f64 = 0.0;
            let ship_sum: f64 = 0.0;
            let lead_sum: f64 = 0.0;
            let max_lead: u32 = 0;

            let bi2: usize = 0;
            while (bi2 < bom.itemCount()) : (bi2 += 1) {
                const it = bom.getItem(bi2) orelse continue;
                if (!it.included) continue;
                const req_qty = bom.effectiveGrossQty(it);

                // Find latest matching available quote for (vid, it.id)
                let matched_q: QuoteRecord? = null;
                let qi2: usize = 0;
                while (qi2 < q_list.len) : (qi2 += 1) {
                    const q = q_list[qi2];
                    if (!q.available) continue;
                    if (std.mem.eql(u8, poolSlice(buf, q.vendor_span), vid) && std.mem.eql(u8, poolSlice(buf, q.item_span), it.id)) {
                        matched_q = q;
                    }
                }
                if (mq := matched_q) {
                    quoted += 1;
                    const eff_qty = if (mq.quoted_qty > 0.0) mq.quoted_qty else req_qty;
                    cost_sum = roundMoney2(cost_sum + mq.quoted_unit_price * eff_qty);
                    ship_sum = roundMoney2(ship_sum + mq.shipping_cost);
                    lead_sum += mq.lead_time_days as f64;
                    if (mq.lead_time_days > max_lead) max_lead = mq.lead_time_days;
                }
            }

            const missing = if (included_bom_count > quoted) (included_bom_count - quoted) else 0;
            const comp = if (included_bom_count > 0) ((quoted as f64) / (included_bom_count as f64)) else 1.0;
            const landed = roundMoney2(cost_sum + ship_sum);
            const avg_lead = if (quoted > 0) (lead_sum / (quoted as f64)) else (v.default_lead_days as f64);

            if (quoted > 0 && landed < min_landed_all) min_landed_all = landed;
            if (quoted > 0 && avg_lead < min_avg_lead_all) min_avg_lead_all = avg_lead;

            cmp.vendor_scores.push(VendorScore{
                vendor_id_span: poolPush(*cmp.strings, vid)?,
                vendor_name_span: poolPush(*cmp.strings, vname)?,
                quoted_items: quoted,
                missing_items: missing,
                completeness_ratio: comp,
                total_cost: cost_sum,
                total_shipping: ship_sum,
                landed_total: landed,
                avg_lead_days: avg_lead,
                max_lead_days: max_lead,
            }) catch return RfqError.OutOfMemory;
        }

        // Compute ranks & weighted composite score (50% cost, 25% leadtime, 25% completeness)
        let scores = cmp.vendor_scores.asMutSlice();
        let best_cost_val: f64 = 1e18;
        let best_lead_val: f64 = 1e18;
        let best_comp_val: f64 = -1.0;

        let i: usize = 0;
        while (i < scores.len) : (i += 1) {
            let c_rank: u32 = 1;
            let l_rank: u32 = 1;
            let j: usize = 0;
            while (j < scores.len) : (j += 1) {
                if (i == j) continue;
                if (scores[j].quoted_items > 0 && (scores[i].quoted_items == 0 || scores[j].landed_total < scores[i].landed_total)) {
                    c_rank += 1;
                }
                if (scores[j].quoted_items > 0 && (scores[i].quoted_items == 0 || scores[j].avg_lead_days < scores[i].avg_lead_days)) {
                    l_rank += 1;
                }
            }
            scores[i].cost_rank = c_rank;
            scores[i].leadtime_rank = l_rank;

            const cost_factor = if (scores[i].quoted_items > 0 && scores[i].landed_total > 0.0 && min_landed_all < 1e17)
                (min_landed_all / scores[i].landed_total)
            else
                0.0;
            const lead_factor = if (scores[i].quoted_items > 0 && scores[i].avg_lead_days > 0.0 && min_avg_lead_all < 1e17)
                (min_avg_lead_all / scores[i].avg_lead_days)
            else
                0.0;
            scores[i].composite_score = roundMoney2((cost_factor * 50.0 + lead_factor * 25.0 + scores[i].completeness_ratio * 25.0));

            if (scores[i].quoted_items > 0) {
                if (scores[i].landed_total < best_cost_val) {
                    best_cost_val = scores[i].landed_total;
                    cmp.lowest_cost_vendor_idx = i;
                }
                if (scores[i].avg_lead_days < best_lead_val) {
                    best_lead_val = scores[i].avg_lead_days;
                    cmp.best_leadtime_vendor_idx = i;
                }
                if (scores[i].composite_score > best_comp_val) {
                    best_comp_val = scores[i].composite_score;
                    cmp.recommended_vendor_idx = i;
                }
            }
        }
        return cmp;
    }

    /// Exports BOM items in RFC-4180 CSV format (compatible with CapBIM Showroom FF&E CSV schedule).
    pub fn exportBomCsv(alloc: std.mem.Allocator, bom: &BomDocument, include_utf8_bom: bool): RfqError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        if (include_utf8_bom) {
            pushSlice(*out, "\xEF\xBB\xBF")?;
        }
        pushSlice(*out, "id,sku,zone_id,category,name,dims,material,unit,net_qty,gross_qty,unit_price,alt_unit_price,line_total,included\r\n")?;
        let summary = bom.calculateSummary(alloc) catch return RfqError.OutOfMemory;
        const lines = summary.lines.asSlice();

        let i: usize = 0;
        while (i < bom.itemCount()) : (i += 1) {
            const it = bom.getItem(i) orelse continue;
            const pl = lines[i];
            escapeCsvField(*out, it.id)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.sku)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.zone_id)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.category)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.name)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.dims)?; pushByte(*out, ',')?;
            escapeCsvField(*out, it.material)?; pushByte(*out, ',')?;
            escapeCsvField(*out, bomUnitCode(it.unit))?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, pl.net_qty)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, pl.gross_qty)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, it.unit_price)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, it.alt_unit_price)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, pl.line_total)?; pushByte(*out, ',')?;
            pushSlice(*out, if (it.included) "true\r\n" else "false\r\n")?;
        }
        return out;
    }

    /// Exports multi-vendor RFQ comparison matrix as RFC-4180 CSV.
    pub fn exportRfqCsv(alloc: std.mem.Allocator, bom: &BomDocument): RfqError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        let cmp = _.compareVendors(alloc, bom)?;
        pushSlice(*out, "vendor_id,vendor_name,quoted_items,missing_items,completeness,total_cost,total_shipping,landed_total,avg_lead_days,cost_rank,leadtime_rank,composite_score\r\n")?;
        const scores = cmp.vendor_scores.asSlice();
        let i: usize = 0;
        while (i < scores.len) : (i += 1) {
            const sc = scores[i];
            escapeCsvField(*out, cmp.vendorIdAt(i) orelse "")?; pushByte(*out, ',')?;
            escapeCsvField(*out, cmp.vendorNameAt(i) orelse "")?; pushByte(*out, ',')?;
            appendU32(*out, sc.quoted_items)?; pushByte(*out, ',')?;
            appendU32(*out, sc.missing_items)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.completeness_ratio)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.total_cost)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.total_shipping)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.landed_total)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.avg_lead_days)?; pushByte(*out, ',')?;
            appendU32(*out, sc.cost_rank)?; pushByte(*out, ',')?;
            appendU32(*out, sc.leadtime_rank)?; pushByte(*out, ',')?;
            appendF64Fixed2(*out, sc.composite_score)?;
            pushSlice(*out, "\r\n")?;
        }
        return out;
    }

    /// Exports structured JSON matching CapBIM Showroom Studio schema (BOM + pricing + RFQ).
    pub fn exportShowroomJson(alloc: std.mem.Allocator, bom: &BomDocument): RfqError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        let summary = bom.calculateSummary(alloc) catch return RfqError.OutOfMemory;
        const rule = bom.pricingRule();

        pushSlice(*out, "{\"project_id\":")?; appendJsonStr(*out, bom.projectId())?;
        pushSlice(*out, ",\"project_name\":")?; appendJsonStr(*out, bom.projectName())?;
        pushSlice(*out, ",\"revision\":")?; appendU32(*out, bom.revision)?;

        pushSlice(*out, ",\"pricing_rule\":{\"currency\":")?; appendJsonStr(*out, rule.currency_code)?;
        pushSlice(*out, ",\"fx_rate_to_base\":")?; appendF64Fixed2(*out, rule.fx_rate_to_base)?;
        pushSlice(*out, ",\"tax_rate_bps\":")?; appendU32(*out, rule.tax_rate_bps)?;
        pushSlice(*out, ",\"freight_rate_bps\":")?; appendU32(*out, rule.freight_rate_bps)?;
        pushSlice(*out, ",\"freight_flat\":")?; appendF64Fixed2(*out, rule.freight_flat)?;
        pushSlice(*out, ",\"global_discount_bps\":")?; appendU32(*out, rule.global_discount_bps)?;
        pushSlice(*out, ",\"default_wastage_bps\":")?; appendU32(*out, rule.default_wastage_bps)?;

        pushSlice(*out, "},\"summary\":{\"subtotal\":")?; appendF64Fixed2(*out, summary.subtotal)?;
        pushSlice(*out, ",\"discount_total\":")?; appendF64Fixed2(*out, summary.discount_total)?;
        pushSlice(*out, ",\"freight_total\":")?; appendF64Fixed2(*out, summary.freight_total)?;
        pushSlice(*out, ",\"tax_total\":")?; appendF64Fixed2(*out, summary.tax_total)?;
        pushSlice(*out, ",\"grand_total\":")?; appendF64Fixed2(*out, summary.grand_total)?;
        pushSlice(*out, ",\"alt_grand_total\":")?; appendF64Fixed2(*out, summary.alt_grand_total)?;
        pushSlice(*out, "},\"zones\":[")?;

        let zi: usize = 0;
        while (zi < bom.zoneCount()) : (zi += 1) {
            if (zi > 0) pushByte(*out, ',')?;
            if (z := bom.getZone(zi)) {
                pushSlice(*out, "{\"id\":")?; appendJsonStr(*out, z.id)?;
                pushSlice(*out, ",\"zh\":")?; appendJsonStr(*out, z.name_zh)?;
                pushSlice(*out, ",\"en\":")?; appendJsonStr(*out, z.name_en)?;
                pushSlice(*out, ",\"level\":")?; appendJsonStr(*out, z.level)?;
                pushSlice(*out, ",\"area_sqm\":")?; appendF64Fixed2(*out, z.area_sqm)?;
                pushByte(*out, '}')?;
            }
        }
        pushSlice(*out, "],\"ffe\":[")?;

        let ii: usize = 0;
        while (ii < bom.itemCount()) : (ii += 1) {
            if (ii > 0) pushByte(*out, ',')?;
            if (it := bom.getItem(ii)) {
                pushSlice(*out, "{\"id\":")?; appendJsonStr(*out, it.id)?;
                pushSlice(*out, ",\"sku\":")?; appendJsonStr(*out, it.sku)?;
                pushSlice(*out, ",\"zone_id\":")?; appendJsonStr(*out, it.zone_id)?;
                pushSlice(*out, ",\"category\":")?; appendJsonStr(*out, it.category)?;
                pushSlice(*out, ",\"name\":")?; appendJsonStr(*out, it.name)?;
                pushSlice(*out, ",\"dims\":")?; appendJsonStr(*out, it.dims)?;
                pushSlice(*out, ",\"mat\":")?; appendJsonStr(*out, it.material)?;
                pushSlice(*out, ",\"unit\":")?; appendJsonStr(*out, bomUnitCode(it.unit))?;
                pushSlice(*out, ",\"takeoff\":")?; appendJsonStr(*out, takeoffKindName(it.takeoff_kind))?;
                pushSlice(*out, ",\"qty\":")?; appendF64Fixed2(*out, it.net_qty)?;
                pushSlice(*out, ",\"wastage_bps\":")?; appendU32(*out, it.wastage_bps)?;
                pushSlice(*out, ",\"price\":")?; appendF64Fixed2(*out, it.unit_price)?;
                pushSlice(*out, ",\"alt_price\":")?; appendF64Fixed2(*out, it.alt_unit_price)?;
                pushSlice(*out, if (it.included) ",\"included\":true}" else ",\"included\":false}")?;
            }
        }

        pushSlice(*out, "],\"rfq\":{\"id\":")?; appendJsonStr(*out, _.rfqId())?;
        pushSlice(*out, ",\"status\":")?; appendJsonStr(*out, rfqStatusName(_.cur_status))?;
        pushSlice(*out, ",\"created_iso\":")?; appendJsonStr(*out, _.createdIso())?;
        pushSlice(*out, ",\"due_iso\":")?; appendJsonStr(*out, _.dueIso())?;
        pushSlice(*out, ",\"awarded_vendor_id\":")?; appendJsonStr(*out, _.awardedVendorId())?;
        pushSlice(*out, ",\"vendors\":[")?;

        let vi: usize = 0;
        while (vi < _.vendorCount()) : (vi += 1) {
            if (vi > 0) pushByte(*out, ',')?;
            if (v := _.getVendor(vi)) {
                pushSlice(*out, "{\"id\":")?; appendJsonStr(*out, v.id)?;
                pushSlice(*out, ",\"name\":")?; appendJsonStr(*out, v.name)?;
                pushSlice(*out, ",\"region\":")?; appendJsonStr(*out, v.region)?;
                pushSlice(*out, ",\"currency\":")?; appendJsonStr(*out, v.currency)?;
                pushSlice(*out, ",\"email\":")?; appendJsonStr(*out, v.contact_email)?;
                pushSlice(*out, ",\"rating_bps\":")?; appendU32(*out, v.rating_bps)?;
                pushSlice(*out, ",\"default_lead_days\":")?; appendU32(*out, v.default_lead_days)?;
                pushByte(*out, '}')?;
            }
        }

        pushSlice(*out, "],\"quotes\":[")?;
        let qi: usize = 0;
        while (qi < _.quoteCount()) : (qi += 1) {
            if (qi > 0) pushByte(*out, ',')?;
            if (q := _.getQuoteLine(qi)) {
                pushSlice(*out, "{\"vendor_id\":")?; appendJsonStr(*out, q.vendor_id)?;
                pushSlice(*out, ",\"bom_item_id\":")?; appendJsonStr(*out, q.bom_item_id)?;
                pushSlice(*out, ",\"unit_price\":")?; appendF64Fixed2(*out, q.quoted_unit_price)?;
                pushSlice(*out, ",\"qty\":")?; appendF64Fixed2(*out, q.quoted_qty)?;
                pushSlice(*out, ",\"moq\":")?; appendF64Fixed2(*out, q.moq)?;
                pushSlice(*out, ",\"lead_time_days\":")?; appendU32(*out, q.lead_time_days)?;
                pushSlice(*out, ",\"shipping_cost\":")?; appendF64Fixed2(*out, q.shipping_cost)?;
                pushSlice(*out, ",\"notes\":")?; appendJsonStr(*out, q.notes)?;
                pushSlice(*out, if (q.available) ",\"available\":true}" else ",\"available\":false}")?;
            }
        }
        pushSlice(*out, "]}}")?;
        return out;
    }

    /// Imports structured Showroom Studio JSON back into `out_bom` and returns the reconstructed `RfqPackage`.
    pub static fn importShowroomJson(alloc: std.mem.Allocator, json_bytes: []const u8, out_bom: *BomDocument): RfqError!RfqPackage {
        let cur = JsonCursor{ src: json_bytes, pos: 0 };
        let key_buf = OwnedBytes.init(alloc);
        let val_buf = OwnedBytes.init(alloc);
        let s1 = OwnedBytes.init(alloc); let s2 = OwnedBytes.init(alloc); let s3 = OwnedBytes.init(alloc);
        let s4 = OwnedBytes.init(alloc); let s5 = OwnedBytes.init(alloc); let s6 = OwnedBytes.init(alloc);
        let s7 = OwnedBytes.init(alloc); let s8 = OwnedBytes.init(alloc); let s9 = OwnedBytes.init(alloc);
        let proj_name = OwnedBytes.init(alloc); let rfq_id = OwnedBytes.init(alloc);
        let rfq_created = OwnedBytes.init(alloc); let rfq_due = OwnedBytes.init(alloc);
        let rfq_awarded = OwnedBytes.init(alloc); let rfq_st = RfqStatus.Draft;
        let pkg = RfqPackage.init(alloc, "rfq-imported", "", "", "")?;

        cur.expectByte('{')?;
        if (cur.peek() != '}') {
            while (true) {
                cur.parseString(*key_buf)?;
                cur.expectByte(':')?;
                const key = key_buf.asSlice();
                if (std.mem.eql(u8, key, "project_name")) {
                    cur.parseString(*proj_name)?;
                } else if (std.mem.eql(u8, key, "revision")) {
                    out_bom.revision = (cur.parseNumber()?) as u32;
                } else if (std.mem.eql(u8, key, "pricing_rule")) {
                    let rule = PricingRule{};
                    s1.clear();
                    cur.expectByte('{')?;
                    if (cur.peek() != '}') {
                        while (true) {
                            cur.parseString(*key_buf)?;
                            cur.expectByte(':')?;
                            const rk = key_buf.asSlice();
                            if (std.mem.eql(u8, rk, "currency")) { cur.parseString(*s1)?; }
                            else if (std.mem.eql(u8, rk, "fx_rate_to_base")) { rule.fx_rate_to_base = cur.parseNumber()?; }
                            else if (std.mem.eql(u8, rk, "tax_rate_bps")) { rule.tax_rate_bps = (cur.parseNumber()?) as u32; }
                            else if (std.mem.eql(u8, rk, "freight_rate_bps")) { rule.freight_rate_bps = (cur.parseNumber()?) as u32; }
                            else if (std.mem.eql(u8, rk, "freight_flat")) { rule.freight_flat = cur.parseNumber()?; }
                            else if (std.mem.eql(u8, rk, "global_discount_bps")) { rule.global_discount_bps = (cur.parseNumber()?) as u32; }
                            else if (std.mem.eql(u8, rk, "default_wastage_bps")) { rule.default_wastage_bps = (cur.parseNumber()?) as u32; }
                            else cur.skipValue(*val_buf)?;
                            const nr = cur.peek() orelse return RfqError.InvalidJson;
                            if (nr == ',') { cur.pos += 1; } else if (nr == '}') { break; } else return RfqError.InvalidJson;
                        }
                    }
                    cur.expectByte('}')?;
                    rule.currency_code = if (s1.length() > 0) s1.asSlice() else "AUD";
                    out_bom.setPricingRule(rule) catch return RfqError.InvalidJson;
                } else if (std.mem.eql(u8, key, "zones")) {
                    cur.expectByte('[')?;
                    if (cur.peek() != ']') {
                        while (true) {
                            s1.clear(); s2.clear(); s3.clear(); s4.clear();
                            let area: f64 = 0.0;
                            cur.expectByte('{')?;
                            if (cur.peek() != '}') {
                                while (true) {
                                    cur.parseString(*key_buf)?; cur.expectByte(':')?;
                                    const zk = key_buf.asSlice();
                                    if (std.mem.eql(u8, zk, "id")) { cur.parseString(*s1)?; }
                                    else if (std.mem.eql(u8, zk, "zh")) { cur.parseString(*s2)?; }
                                    else if (std.mem.eql(u8, zk, "en")) { cur.parseString(*s3)?; }
                                    else if (std.mem.eql(u8, zk, "level")) { cur.parseString(*s4)?; }
                                    else if (std.mem.eql(u8, zk, "area_sqm")) { area = cur.parseNumber()?; }
                                    else cur.skipValue(*val_buf)?;
                                    const nz = cur.peek() orelse return RfqError.InvalidJson;
                                    if (nz == ',') { cur.pos += 1; } else if (nz == '}') { break; } else return RfqError.InvalidJson;
                                }
                            }
                            cur.expectByte('}')?;
                            * = out_bom.addZone(BomZone{
                                id: s1.asSlice(), name_zh: s2.asSlice(), name_en: s3.asSlice(), level: s4.asSlice(), area_sqm: area,
                            }) catch return RfqError.InvalidJson;
                            const nza = cur.peek() orelse return RfqError.InvalidJson;
                            if (nza == ',') { cur.pos += 1; } else if (nza == ']') { break; } else return RfqError.InvalidJson;
                        }
                    }
                    cur.expectByte(']')?;
                } else if (std.mem.eql(u8, key, "ffe")) {
                    cur.expectByte('[')?;
                    if (cur.peek() != ']') {
                        while (true) {
                            s1.clear(); s2.clear(); s3.clear(); s4.clear(); s5.clear(); s6.clear(); s7.clear(); s8.clear(); s9.clear();
                            let qty: f64 = 1.0; let w_bps: u32 = 0; let pr: f64 = 0.0; let alt_pr: f64 = 0.0; let inc = true;
                            cur.expectByte('{')?;
                            if (cur.peek() != '}') {
                                while (true) {
                                    cur.parseString(*key_buf)?; cur.expectByte(':')?;
                                    const fk = key_buf.asSlice();
                                    if (std.mem.eql(u8, fk, "id")) { cur.parseString(*s1)?; }
                                    else if (std.mem.eql(u8, fk, "sku")) { cur.parseString(*s2)?; }
                                    else if (std.mem.eql(u8, fk, "zone_id")) { cur.parseString(*s3)?; }
                                    else if (std.mem.eql(u8, fk, "category")) { cur.parseString(*s4)?; }
                                    else if (std.mem.eql(u8, fk, "name")) { cur.parseString(*s5)?; }
                                    else if (std.mem.eql(u8, fk, "dims")) { cur.parseString(*s6)?; }
                                    else if (std.mem.eql(u8, fk, "mat")) { cur.parseString(*s7)?; }
                                    else if (std.mem.eql(u8, fk, "unit")) { cur.parseString(*s8)?; }
                                    else if (std.mem.eql(u8, fk, "takeoff")) { cur.parseString(*s9)?; }
                                    else if (std.mem.eql(u8, fk, "qty")) { qty = cur.parseNumber()?; }
                                    else if (std.mem.eql(u8, fk, "wastage_bps")) { w_bps = (cur.parseNumber()?) as u32; }
                                    else if (std.mem.eql(u8, fk, "price")) { pr = cur.parseNumber()?; }
                                    else if (std.mem.eql(u8, fk, "alt_price")) { alt_pr = cur.parseNumber()?; }
                                    else if (std.mem.eql(u8, fk, "included")) { inc = cur.parseBool()?; }
                                    else cur.skipValue(*val_buf)?;
                                    const nf = cur.peek() orelse return RfqError.InvalidJson;
                                    if (nf == ',') { cur.pos += 1; } else if (nf == '}') { break; } else return RfqError.InvalidJson;
                                }
                            }
                            cur.expectByte('}')?;
                            * = out_bom.addItem(BomItem{
                                id: s1.asSlice(), sku: s2.asSlice(), zone_id: s3.asSlice(), category: s4.asSlice(),
                                name: s5.asSlice(), dims: s6.asSlice(), material: s7.asSlice(),
                                unit: parseBomUnit(s8.asSlice()), takeoff_kind: parseTakeoffKind(s9.asSlice()),
                                net_qty: qty, wastage_bps: w_bps, unit_price: pr, alt_unit_price: alt_pr, included: inc,
                            }) catch return RfqError.InvalidJson;
                            const nfa = cur.peek() orelse return RfqError.InvalidJson;
                            if (nfa == ',') { cur.pos += 1; } else if (nfa == ']') { break; } else return RfqError.InvalidJson;
                        }
                    }
                    cur.expectByte(']')?;
                } else if (std.mem.eql(u8, key, "rfq")) {
                    cur.expectByte('{')?;
                    if (cur.peek() != '}') {
                        while (true) {
                            cur.parseString(*key_buf)?; cur.expectByte(':')?;
                            const qk = key_buf.asSlice();
                            if (std.mem.eql(u8, qk, "id")) { cur.parseString(*rfq_id)?; }
                            else if (std.mem.eql(u8, qk, "status")) { cur.parseString(*val_buf)?; rfq_st = parseRfqStatus(val_buf.asSlice()); }
                            else if (std.mem.eql(u8, qk, "created_iso")) { cur.parseString(*rfq_created)?; }
                            else if (std.mem.eql(u8, qk, "due_iso")) { cur.parseString(*rfq_due)?; }
                            else if (std.mem.eql(u8, qk, "awarded_vendor_id")) { cur.parseString(*rfq_awarded)?; }
                            else if (std.mem.eql(u8, qk, "vendors")) {
                                cur.expectByte('[')?;
                                if (cur.peek() != ']') {
                                    while (true) {
                                        s1.clear(); s2.clear(); s3.clear(); s4.clear(); s5.clear();
                                        let r_bps: u32 = 4500; let d_lead: u32 = 21;
                                        cur.expectByte('{')?;
                                        if (cur.peek() != '}') {
                                            while (true) {
                                                cur.parseString(*key_buf)?; cur.expectByte(':')?;
                                                const vk = key_buf.asSlice();
                                                if (std.mem.eql(u8, vk, "id")) { cur.parseString(*s1)?; }
                                                else if (std.mem.eql(u8, vk, "name")) { cur.parseString(*s2)?; }
                                                else if (std.mem.eql(u8, vk, "region")) { cur.parseString(*s3)?; }
                                                else if (std.mem.eql(u8, vk, "currency")) { cur.parseString(*s4)?; }
                                                else if (std.mem.eql(u8, vk, "email")) { cur.parseString(*s5)?; }
                                                else if (std.mem.eql(u8, vk, "rating_bps")) { r_bps = (cur.parseNumber()?) as u32; }
                                                else if (std.mem.eql(u8, vk, "default_lead_days")) { d_lead = (cur.parseNumber()?) as u32; }
                                                else cur.skipValue(*val_buf)?;
                                                const nv = cur.peek() orelse return RfqError.InvalidJson;
                                                if (nv == ',') { cur.pos += 1; } else if (nv == '}') { break; } else return RfqError.InvalidJson;
                                            }
                                        }
                                        cur.expectByte('}')?;
                                        * = pkg.addVendor(VendorInfo{
                                            id: s1.asSlice(), name: s2.asSlice(), region: s3.asSlice(),
                                            currency: s4.asSlice(), contact_email: s5.asSlice(),
                                            rating_bps: r_bps, default_lead_days: d_lead,
                                        })?;
                                        const nva = cur.peek() orelse return RfqError.InvalidJson;
                                        if (nva == ',') { cur.pos += 1; } else if (nva == ']') { break; } else return RfqError.InvalidJson;
                                    }
                                }
                                cur.expectByte(']')?;
                            } else if (std.mem.eql(u8, qk, "quotes")) {
                                cur.expectByte('[')?;
                                if (cur.peek() != ']') {
                                    while (true) {
                                        s1.clear(); s2.clear(); s3.clear();
                                        let up: f64 = 0.0; let qq: f64 = 1.0; let moq: f64 = 1.0; let lt: u32 = 21; let sh: f64 = 0.0; let avail = true;
                                        cur.expectByte('{')?;
                                        if (cur.peek() != '}') {
                                            while (true) {
                                                cur.parseString(*key_buf)?; cur.expectByte(':')?;
                                                const lk = key_buf.asSlice();
                                                if (std.mem.eql(u8, lk, "vendor_id")) { cur.parseString(*s1)?; }
                                                else if (std.mem.eql(u8, lk, "bom_item_id")) { cur.parseString(*s2)?; }
                                                else if (std.mem.eql(u8, lk, "notes")) { cur.parseString(*s3)?; }
                                                else if (std.mem.eql(u8, lk, "unit_price")) { up = cur.parseNumber()?; }
                                                else if (std.mem.eql(u8, lk, "qty")) { qq = cur.parseNumber()?; }
                                                else if (std.mem.eql(u8, lk, "moq")) { moq = cur.parseNumber()?; }
                                                else if (std.mem.eql(u8, lk, "lead_time_days")) { lt = (cur.parseNumber()?) as u32; }
                                                else if (std.mem.eql(u8, lk, "shipping_cost")) { sh = cur.parseNumber()?; }
                                                else if (std.mem.eql(u8, lk, "available")) { avail = cur.parseBool()?; }
                                                else cur.skipValue(*val_buf)?;
                                                const nl = cur.peek() orelse return RfqError.InvalidJson;
                                                if (nl == ',') { cur.pos += 1; } else if (nl == '}') { break; } else return RfqError.InvalidJson;
                                            }
                                        }
                                        cur.expectByte('}')?;
                                        * = pkg.addQuoteLine(RfqQuoteLine{
                                            vendor_id: s1.asSlice(), bom_item_id: s2.asSlice(),
                                            quoted_unit_price: up, quoted_qty: qq, moq: moq,
                                            lead_time_days: lt, shipping_cost: sh, notes: s3.asSlice(), available: avail,
                                        })?;
                                        const nla = cur.peek() orelse return RfqError.InvalidJson;
                                        if (nla == ',') { cur.pos += 1; } else if (nla == ']') { break; } else return RfqError.InvalidJson;
                                    }
                                }
                                cur.expectByte(']')?;
                            } else {
                                cur.skipValue(*val_buf)?;
                            }
                            const nrf = cur.peek() orelse return RfqError.InvalidJson;
                            if (nrf == ',') { cur.pos += 1; } else if (nrf == '}') { break; } else return RfqError.InvalidJson;
                        }
                    }
                    cur.expectByte('}')?;
                } else {
                    cur.skipValue(*val_buf)?;
                }
                const next = cur.peek() orelse return RfqError.InvalidJson;
                if (next == ',') { cur.pos += 1; } else if (next == '}') { break; } else return RfqError.InvalidJson;
            }
        }
        cur.expectByte('}')?;

        if (rfq_id.length() > 0) pkg.rfq_id_span = poolPush(*pkg.strings, rfq_id.asSlice())?;
        if (proj_name.length() > 0) pkg.project_name_span = poolPush(*pkg.strings, proj_name.asSlice())?;
        if (rfq_created.length() > 0) pkg.created_iso_span = poolPush(*pkg.strings, rfq_created.asSlice())?;
        if (rfq_due.length() > 0) pkg.due_iso_span = poolPush(*pkg.strings, rfq_due.asSlice())?;
        if (rfq_awarded.length() > 0) pkg.awarded_vendor_span = poolPush(*pkg.strings, rfq_awarded.asSlice())?;
        pkg.cur_status = rfq_st;
        return pkg;
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.vendors.~init();
        _.quotes.~init();
        _.vendor_by_id.~init();
    }
}
