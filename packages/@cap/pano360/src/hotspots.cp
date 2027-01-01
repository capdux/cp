// @cap/pano360 — 360-degree staging pins, furniture/product hotspots,
// seam-safe equirectangular brush & polygon mask rasterizer, and multi-room tour graph.
// Pure Safe CP, zero unsafe, zero FFI, Strict-RAII compliant.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";
import {
    PI,
    TWO_PI,
    DEG_TO_RAD,
    Vec3,
    SphericalCoord,
    UvCoord,
    ScreenPoint,
    PanoCamera,
    clampF64,
    wrapUnit,
    wrapYawDeg,
    sphericalToVec3,
    vec3ToEquirectUv,
    equirectUvToVec3,
    projectVec3ToScreen,
} from "./projection.cp";

pub err HotspotError {
    OutOfMemory,
    NotFound,
    DuplicateId,
    InvalidDimensions,
    InvalidJson,
    InvalidPolygon,
}

pub enum HotspotKind {
    Navigation,
    Product,
    StagingPin,
    Annotation,
    Measure,
}

pub fn hotspotKindName(kind: HotspotKind): []const u8 {
    if (kind == HotspotKind.Navigation) return "navigation";
    if (kind == HotspotKind.Product) return "product";
    if (kind == HotspotKind.StagingPin) return "staging_pin";
    if (kind == HotspotKind.Annotation) return "annotation";
    return "measure";
}

pub fn parseHotspotKind(raw: []const u8): HotspotKind {
    if (std.mem.eql(u8, raw, "product")) return HotspotKind.Product;
    if (std.mem.eql(u8, raw, "staging_pin")) return HotspotKind.StagingPin;
    if (std.mem.eql(u8, raw, "annotation")) return HotspotKind.Annotation;
    if (std.mem.eql(u8, raw, "measure")) return HotspotKind.Measure;
    return HotspotKind.Navigation;
}

struct StrSpan {
    start: u32 = 0;
    len: u32 = 0;
}

fn pushSlice(out: *OwnedBytes, data: []const u8): HotspotError!void {
    out.appendSlice(data) catch return HotspotError.OutOfMemory;
}

fn pushByte(out: *OwnedBytes, b: u8): HotspotError!void {
    out.appendByte(b) catch return HotspotError.OutOfMemory;
}

fn poolPush(pool: *OwnedBytes, text: []const u8): HotspotError!StrSpan {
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
// Self-Contained RFC-8259 JSON Helpers
// ============================================================================

fn appendJsonStr(out: *OwnedBytes, s: []const u8): HotspotError!void {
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
            const rendered = std.fmt.bufPrint(esc[0..], "\\u{x:0>4}", .{ch}) catch return HotspotError.OutOfMemory;
            pushSlice(out, rendered)?;
        } else { pushByte(out, ch)?; }
    }
    pushByte(out, '"')?;
}

fn appendF64(out: *OwnedBytes, val: f64): HotspotError!void {
    if (std.math.isNan(val) || std.math.isInf(val)) { pushByte(out, '0')?; return; }
    let tmp: [64]u8 = undefined;
    const rendered = std.fmt.bufPrint(tmp[0..], "{d:.4}", .{val}) catch return HotspotError.OutOfMemory;
    pushSlice(out, rendered)?;
}

struct JsonCursor {
    src: []const u8;
    pos: usize = 0;

    fn skipWs(*_) {
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            if (c == ' ' || c == '\t' || c == '\r' || c == '\n') { _.pos += 1; } else break;
        }
    }
    fn peek(*_): u8? { _.skipWs(); if (_.pos >= _.src.len) return null; return _.src[_.pos]; }
    fn expectByte(*_, b: u8): HotspotError!void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != b) return HotspotError.InvalidJson;
        _.pos += 1;
    }
    fn parseString(*_, out: *OwnedBytes): HotspotError!void {
        _.skipWs();
        if (_.pos >= _.src.len || _.src[_.pos] != '"') return HotspotError.InvalidJson;
        _.pos += 1;
        out.clear();
        while (_.pos < _.src.len) {
            const c = _.src[_.pos];
            _.pos += 1;
            if (c == '"') return;
            if (c == '\\') {
                if (_.pos >= _.src.len) return HotspotError.InvalidJson;
                const esc = _.src[_.pos];
                _.pos += 1;
                if (esc == '"' || esc == '\\' || esc == '/') { pushByte(out, esc)?; }
                else if (esc == 'n') { pushByte(out, '\n')?; }
                else if (esc == 'r') { pushByte(out, '\r')?; }
                else if (esc == 't') { pushByte(out, '\t')?; }
                else if (esc == 'b') { pushByte(out, 0x08)?; }
                else if (esc == 'f') { pushByte(out, 0x0c)?; }
                else if (esc == 'u') {
                    if (_.pos + 4 > _.src.len) return HotspotError.InvalidJson;
                    const cp = std.fmt.parseInt(u21, _.src[_.pos .. _.pos + 4], 16) catch return HotspotError.InvalidJson;
                    _.pos += 4;
                    let utf8_buf: [4]u8 = undefined;
                    const n = std.unicode.utf8Encode(cp, utf8_buf[0..]) catch return HotspotError.InvalidJson;
                    pushSlice(out, utf8_buf[0..n])?;
                } else return HotspotError.InvalidJson;
            } else pushByte(out, c)?;
        }
        return HotspotError.InvalidJson;
    }
    fn parseNumber(*_): HotspotError!f64 {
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
        if (!has_digit) return HotspotError.InvalidJson;
        return std.fmt.parseFloat(f64, _.src[start.._.pos]) catch return HotspotError.InvalidJson;
    }
    fn parseBool(*_): HotspotError!bool {
        _.skipWs();
        if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "true")) { _.pos += 4; return true; }
        if (_.pos + 5 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 5], "false")) { _.pos += 5; return false; }
        return HotspotError.InvalidJson;
    }
    fn skipValue(*_, scratch: *OwnedBytes): HotspotError!void {
        const ch = _.peek() orelse return HotspotError.InvalidJson;
        if (ch == '"') { _.parseString(scratch)?; return; }
        if (ch == '{') {
            _.pos += 1;
            if (_.peek() == '}') { _.pos += 1; return; }
            while (true) {
                _.parseString(scratch)?; _.expectByte(':')?; _.skipValue(scratch)?;
                const next = _.peek() orelse return HotspotError.InvalidJson;
                if (next == ',') { _.pos += 1; } else if (next == '}') { _.pos += 1; return; } else return HotspotError.InvalidJson;
            }
        }
        if (ch == '[') {
            _.pos += 1;
            if (_.peek() == ']') { _.pos += 1; return; }
            while (true) {
                _.skipValue(scratch)?;
                const next = _.peek() orelse return HotspotError.InvalidJson;
                if (next == ',') { _.pos += 1; } else if (next == ']') { _.pos += 1; return; } else return HotspotError.InvalidJson;
            }
        }
        if (ch == 't' || ch == 'f') { * = _.parseBool()?; return; }
        if (ch == 'n') {
            if (_.pos + 4 <= _.src.len && std.mem.eql(u8, _.src[_.pos .. _.pos + 4], "null")) { _.pos += 4; return; }
            return HotspotError.InvalidJson;
        }
        * = _.parseNumber()?;
    }
}

// ============================================================================
// Hotspot & PanoScene
// ============================================================================

pub struct Hotspot {
    pub id: []const u8 = "";
    pub kind: HotspotKind = HotspotKind.Navigation;
    pub yaw_deg: f64 = 0.0;
    pub pitch_deg: f64 = 0.0;
    pub radius_deg: f64 = 8.0;
    pub target_scene_id: []const u8 = "";
    pub label_zh: []const u8 = "";
    pub label_en: []const u8 = "";
    pub product_sku: []const u8 = "";
    pub payload_json: []const u8 = "";
    pub enabled: bool = true;
}

pub struct HotspotHit {
    pub hotspot_index: usize = 0;
    pub angular_distance_deg: f64 = 0.0;
    pub screen_distance_px: f64 = 0.0;
    pub screen_point: ScreenPoint = ScreenPoint{},
}

struct HotspotRecord {
    id_span: StrSpan = StrSpan{},
    kind: HotspotKind = HotspotKind.Navigation,
    yaw_deg: f64 = 0.0,
    pitch_deg: f64 = 0.0,
    radius_deg: f64 = 8.0,
    target_span: StrSpan = StrSpan{},
    label_zh_span: StrSpan = StrSpan{},
    label_en_span: StrSpan = StrSpan{},
    sku_span: StrSpan = StrSpan{},
    payload_span: StrSpan = StrSpan{},
    enabled: bool = true,
}

fn appendHotspotJson(out: *OwnedBytes, buf: []const u8, rec: HotspotRecord): HotspotError!void {
    pushSlice(out, "{\"id\":")?; appendJsonStr(out, poolSlice(buf, rec.id_span))?;
    pushSlice(out, ",\"kind\":")?; appendJsonStr(out, hotspotKindName(rec.kind))?;
    pushSlice(out, ",\"yaw\":")?; appendF64(out, rec.yaw_deg)?;
    pushSlice(out, ",\"pitch\":")?; appendF64(out, rec.pitch_deg)?;
    pushSlice(out, ",\"radius_deg\":")?; appendF64(out, rec.radius_deg)?;
    pushSlice(out, ",\"target\":")?; appendJsonStr(out, poolSlice(buf, rec.target_span))?;
    pushSlice(out, ",\"zh\":")?; appendJsonStr(out, poolSlice(buf, rec.label_zh_span))?;
    pushSlice(out, ",\"en\":")?; appendJsonStr(out, poolSlice(buf, rec.label_en_span))?;
    pushSlice(out, ",\"sku\":")?; appendJsonStr(out, poolSlice(buf, rec.sku_span))?;
    pushSlice(out, ",\"payload\":")?; appendJsonStr(out, poolSlice(buf, rec.payload_span))?;
    pushSlice(out, if (rec.enabled) ",\"enabled\":true}" else ",\"enabled\":false}")?;
}

fn appendSceneHeaderJson(out: *OwnedBytes, id: []const u8, zh: []const u8, en: []const u8, uri: []const u8, yaw: f64, pitch: f64, fov: f64): HotspotError!void {
    pushSlice(out, "{\"id\":")?; appendJsonStr(out, id)?;
    pushSlice(out, ",\"title_zh\":")?; appendJsonStr(out, zh)?;
    pushSlice(out, ",\"title_en\":")?; appendJsonStr(out, en)?;
    pushSlice(out, ",\"pano_uri\":")?; appendJsonStr(out, uri)?;
    pushSlice(out, ",\"pano_init\":{\"yaw\":")?; appendF64(out, yaw)?;
    pushSlice(out, ",\"pitch\":")?; appendF64(out, pitch)?;
    pushSlice(out, ",\"fov\":")?; appendF64(out, fov)?;
    pushSlice(out, "},\"hotspots\":[")?;
}

fn parseHotspotRecord(cur: *JsonCursor, key_buf: *OwnedBytes, val_buf: *OwnedBytes, hs_strings: *OwnedBytes): HotspotError!HotspotRecord {
    cur.expectByte('{')?;
    let rec = HotspotRecord{};
    if (cur.peek() != '}') {
        while (true) {
            cur.parseString(key_buf)?; cur.expectByte(':')?;
            const hk = key_buf.asSlice();
            if (std.mem.eql(u8, hk, "id")) { cur.parseString(val_buf)?; rec.id_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "kind")) { cur.parseString(val_buf)?; rec.kind = parseHotspotKind(val_buf.asSlice()); }
            else if (std.mem.eql(u8, hk, "yaw")) { rec.yaw_deg = cur.parseNumber()?; }
            else if (std.mem.eql(u8, hk, "pitch")) { rec.pitch_deg = cur.parseNumber()?; }
            else if (std.mem.eql(u8, hk, "radius_deg")) { rec.radius_deg = cur.parseNumber()?; }
            else if (std.mem.eql(u8, hk, "target")) { cur.parseString(val_buf)?; rec.target_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "zh")) { cur.parseString(val_buf)?; rec.label_zh_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "en")) { cur.parseString(val_buf)?; rec.label_en_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "sku")) { cur.parseString(val_buf)?; rec.sku_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "payload")) { cur.parseString(val_buf)?; rec.payload_span = poolPush(hs_strings, val_buf.asSlice())?; }
            else if (std.mem.eql(u8, hk, "enabled")) { rec.enabled = cur.parseBool()?; }
            else cur.skipValue(val_buf)?;
            const nh = cur.peek() orelse return HotspotError.InvalidJson;
            if (nh == ',') { cur.pos += 1; } else if (nh == '}') { break; } else return HotspotError.InvalidJson;
        }
    }
    cur.expectByte('}')?;
    return rec;
}

pub struct PanoScene {
    strings: OwnedBytes,
    records: ManagedVec<HotspotRecord>,
    id_map: ManagedStringMap<usize>,
    id_span: StrSpan = StrSpan{},
    title_zh_span: StrSpan = StrSpan{},
    title_en_span: StrSpan = StrSpan{},
    pano_uri_span: StrSpan = StrSpan{},
    pub init_yaw_deg: f64 = 0.0,
    pub init_pitch_deg: f64 = -3.0,
    pub init_fov_deg: f64 = 72.0,

    pub static fn init(alloc: std.mem.Allocator, scene_id: []const u8, title_zh: []const u8, title_en: []const u8, pano_uri: []const u8, init_yaw_deg: f64, init_pitch_deg: f64, init_fov_deg: f64): HotspotError!PanoScene {
        let strings = OwnedBytes.init(alloc);
        const id_span = poolPush(*strings, scene_id)?;
        const zh_span = poolPush(*strings, title_zh)?;
        const en_span = poolPush(*strings, title_en)?;
        const uri_span = poolPush(*strings, pano_uri)?;
        return PanoScene{
            strings: move strings, records: ManagedVec<HotspotRecord>.init(alloc), id_map: ManagedStringMap<usize>.init(alloc),
            id_span: id_span, title_zh_span: zh_span, title_en_span: en_span, pano_uri_span: uri_span,
            init_yaw_deg: wrapYawDeg(init_yaw_deg), init_pitch_deg: clampF64(init_pitch_deg, -85.0, 85.0),
            init_fov_deg: clampF64(init_fov_deg, 35.0, 110.0),
        };
    }

    pub fn id(): []const u8 { return poolSlice(_.strings.asSlice(), _.id_span); }
    pub fn titleZh(): []const u8 { return poolSlice(_.strings.asSlice(), _.title_zh_span); }
    pub fn titleEn(): []const u8 { return poolSlice(_.strings.asSlice(), _.title_en_span); }
    pub fn panoUri(): []const u8 { return poolSlice(_.strings.asSlice(), _.pano_uri_span); }
    pub fn defaultCamera(): PanoCamera { return PanoCamera.init(_.init_yaw_deg, _.init_pitch_deg, _.init_fov_deg); }
    pub fn hotspotCount(): usize { return _.records.length(); }

    pub fn addHotspot(*_, hs: Hotspot): HotspotError!usize {
        if (hs.id.len > 0 && _.id_map.contains(hs.id)) return HotspotError.DuplicateId;
        const rec = HotspotRecord{
            id_span: poolPush(*_.strings, hs.id)?, kind: hs.kind, yaw_deg: wrapYawDeg(hs.yaw_deg),
            pitch_deg: clampF64(hs.pitch_deg, -90.0, 90.0), radius_deg: if (hs.radius_deg > 0.0) hs.radius_deg else 8.0,
            target_span: poolPush(*_.strings, hs.target_scene_id)?, label_zh_span: poolPush(*_.strings, hs.label_zh)?,
            label_en_span: poolPush(*_.strings, hs.label_en)?, sku_span: poolPush(*_.strings, hs.product_sku)?,
            payload_span: poolPush(*_.strings, hs.payload_json)?, enabled: hs.enabled,
        };
        const idx = _.records.length();
        _.records.push(rec) catch return HotspotError.OutOfMemory;
        if (hs.id.len > 0) _.id_map.put(hs.id, idx) catch return HotspotError.OutOfMemory;
        return idx;
    }

    pub fn setHotspotEnabled(*_, hotspot_id: []const u8, enabled: bool): bool {
        if (idx := _.id_map.get(hotspot_id)) { let slice = _.records.asMutSlice(); slice[idx].enabled = enabled; return true; }
        return false;
    }

    pub fn getHotspot(idx: usize): Hotspot? {
        if (rec := _.records.get(idx)) {
            const buf = _.strings.asSlice();
            return Hotspot{
                id: poolSlice(buf, rec.id_span), kind: rec.kind, yaw_deg: rec.yaw_deg, pitch_deg: rec.pitch_deg,
                radius_deg: rec.radius_deg, target_scene_id: poolSlice(buf, rec.target_span),
                label_zh: poolSlice(buf, rec.label_zh_span), label_en: poolSlice(buf, rec.label_en_span),
                product_sku: poolSlice(buf, rec.sku_span), payload_json: poolSlice(buf, rec.payload_span),
                enabled: rec.enabled,
            };
        }
        return null;
    }

    pub fn findHotspot(hotspot_id: []const u8): Hotspot? {
        if (idx := _.id_map.get(hotspot_id)) return _.getHotspot(idx);
        return null;
    }

    pub fn hitTestSpherical(coord: SphericalCoord, max_angle_deg: f64): HotspotHit? {
        const query_vec = sphericalToVec3(coord);
        let best_idx: usize? = null;
        let best_ang: f64 = 1e9;
        const recs = _.records.asSlice();
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            const rec = recs[i];
            if (!rec.enabled) continue;
            const ang = query_vec.angleToDeg(sphericalToVec3(SphericalCoord.init(rec.yaw_deg, rec.pitch_deg)));
            const limit = if (max_angle_deg > 0.0) max_angle_deg else rec.radius_deg;
            if (ang <= limit && ang < best_ang) {
                best_ang = ang;
                best_idx = i;
            }
        }
        if (idx := best_idx) return HotspotHit{ hotspot_index: idx, angular_distance_deg: best_ang };
        return null;
    }

    pub fn hitTestScreen(px: f64, py: f64, cam: PanoCamera, viewport_w: f64, viewport_h: f64, hit_radius_px: f64): HotspotHit? {
        let best_idx: usize? = null;
        let best_dist: f64 = 1e9;
        let best_ang: f64 = 0.0;
        let best_pt = ScreenPoint{};
        const cam_dir = cam.lookDirection();
        const recs = _.records.asSlice();
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            const rec = recs[i];
            if (!rec.enabled) continue;
            const hs_vec = sphericalToVec3(SphericalCoord.init(rec.yaw_deg, rec.pitch_deg));
            const sp = projectVec3ToScreen(hs_vec, cam, viewport_w, viewport_h);
            if (!sp.visible || sp.depth < 0.12) continue;
            const dist = std.math.sqrt((sp.x - px) * (sp.x - px) + (sp.y - py) * (sp.y - py));
            if (dist <= hit_radius_px && dist < best_dist) {
                best_dist = dist;
                best_idx = i;
                best_ang = cam_dir.angleToDeg(hs_vec);
                best_pt = sp;
            }
        }
        if (idx := best_idx) {
            return HotspotHit{ hotspot_index: idx, angular_distance_deg: best_ang, screen_distance_px: best_dist, screen_point: best_pt };
        }
        return null;
    }

    pub fn projectVisibleHotspots(alloc: std.mem.Allocator, cam: PanoCamera, viewport_w: f64, viewport_h: f64, margin_px: f64): HotspotError!ManagedVec<HotspotHit> {
        let out = ManagedVec<HotspotHit>.init(alloc);
        const cam_dir = cam.lookDirection();
        const recs = _.records.asSlice();
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            const rec = recs[i];
            if (!rec.enabled) continue;
            const hs_vec = sphericalToVec3(SphericalCoord.init(rec.yaw_deg, rec.pitch_deg));
            const sp = projectVec3ToScreen(hs_vec, cam, viewport_w, viewport_h);
            if (!sp.visible || sp.depth < 0.12) continue;
            if (sp.x < margin_px || sp.x > viewport_w - margin_px || sp.y < margin_px || sp.y > viewport_h - margin_px) continue;
            out.push(HotspotHit{ hotspot_index: i, angular_distance_deg: cam_dir.angleToDeg(hs_vec), screen_point: sp }) catch return HotspotError.OutOfMemory;
        }
        return out;
    }

    pub fn exportJson(alloc: std.mem.Allocator): HotspotError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        const buf = _.strings.asSlice();
        appendSceneHeaderJson(*out, _.id(), _.titleZh(), _.titleEn(), _.panoUri(), _.init_yaw_deg, _.init_pitch_deg, _.init_fov_deg)?;
        const recs = _.records.asSlice();
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            if (i > 0) pushByte(*out, ',')?;
            appendHotspotJson(*out, buf, recs[i])?;
        }
        pushSlice(*out, "]}")?;
        return out;
    }

    static fn parseSceneFromCursor(alloc: std.mem.Allocator, cur: *JsonCursor): HotspotError!PanoScene {
        cur.expectByte('{')?;
        let key_buf = OwnedBytes.init(alloc); let val_buf = OwnedBytes.init(alloc);
        let scene_id = OwnedBytes.init(alloc); let title_zh = OwnedBytes.init(alloc);
        let title_en = OwnedBytes.init(alloc); let pano_uri = OwnedBytes.init(alloc);
        let init_yaw: f64 = 0.0; let init_pitch: f64 = -3.0; let init_fov: f64 = 72.0;
        let hs_strings = OwnedBytes.init(alloc);
        let hs_records = ManagedVec<HotspotRecord>.init(alloc);

        if (cur.peek() != '}') {
            while (true) {
                cur.parseString(*key_buf)?; cur.expectByte(':')?;
                const key = key_buf.asSlice();
                if (std.mem.eql(u8, key, "id")) { cur.parseString(*scene_id)?; }
                else if (std.mem.eql(u8, key, "title_zh")) { cur.parseString(*title_zh)?; }
                else if (std.mem.eql(u8, key, "title_en")) { cur.parseString(*title_en)?; }
                else if (std.mem.eql(u8, key, "pano_uri")) { cur.parseString(*pano_uri)?; }
                else if (std.mem.eql(u8, key, "pano_init")) {
                    cur.expectByte('{')?;
                    if (cur.peek() != '}') {
                        while (true) {
                            cur.parseString(*key_buf)?; cur.expectByte(':')?;
                            const pk = key_buf.asSlice();
                            if (std.mem.eql(u8, pk, "yaw") || std.mem.eql(u8, pk, "lon")) { init_yaw = cur.parseNumber()?; }
                            else if (std.mem.eql(u8, pk, "pitch") || std.mem.eql(u8, pk, "lat")) { init_pitch = cur.parseNumber()?; }
                            else if (std.mem.eql(u8, pk, "fov")) { init_fov = cur.parseNumber()?; }
                            else cur.skipValue(*val_buf)?;
                            const np = cur.peek() orelse return HotspotError.InvalidJson;
                            if (np == ',') { cur.pos += 1; } else if (np == '}') { break; } else return HotspotError.InvalidJson;
                        }
                    }
                    cur.expectByte('}')?;
                } else if (std.mem.eql(u8, key, "hotspots")) {
                    cur.expectByte('[')?;
                    if (cur.peek() != ']') {
                        while (true) {
                            const rec = parseHotspotRecord(cur, *key_buf, *val_buf, *hs_strings)?;
                            hs_records.push(rec) catch return HotspotError.OutOfMemory;
                            const na = cur.peek() orelse return HotspotError.InvalidJson;
                            if (na == ',') { cur.pos += 1; } else if (na == ']') { break; } else return HotspotError.InvalidJson;
                        }
                    }
                    cur.expectByte(']')?;
                } else cur.skipValue(*val_buf)?;
                const ns = cur.peek() orelse return HotspotError.InvalidJson;
                if (ns == ',') { cur.pos += 1; } else if (ns == '}') { break; } else return HotspotError.InvalidJson;
            }
        }
        cur.expectByte('}')?;

        let scene = PanoScene.init(alloc, scene_id.asSlice(), title_zh.asSlice(), title_en.asSlice(), pano_uri.asSlice(), init_yaw, init_pitch, init_fov)?;
        const hs_buf = hs_strings.asSlice();
        const recs = hs_records.asSlice();
        let i: usize = 0;
        while (i < recs.len) : (i += 1) {
            const r = recs[i];
            * = scene.addHotspot(Hotspot{
                id: poolSlice(hs_buf, r.id_span), kind: r.kind, yaw_deg: r.yaw_deg, pitch_deg: r.pitch_deg, radius_deg: r.radius_deg,
                target_scene_id: poolSlice(hs_buf, r.target_span), label_zh: poolSlice(hs_buf, r.label_zh_span),
                label_en: poolSlice(hs_buf, r.label_en_span), product_sku: poolSlice(hs_buf, r.sku_span),
                payload_json: poolSlice(hs_buf, r.payload_span), enabled: r.enabled,
            })?;
        }
        return scene;
    }

    pub static fn importJson(alloc: std.mem.Allocator, json_bytes: []const u8): HotspotError!PanoScene {
        let cur = JsonCursor{ src: json_bytes, pos: 0 };
        return PanoScene.parseSceneFromCursor(alloc, *cur);
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.strings.~init();
        _.records.~init();
        _.id_map.~init();
    }
}

// ============================================================================
// Seam-Safe 360-Degree Equirectangular Mask Canvas
// ============================================================================

pub struct MaskBounds {
    pub min_x: u32 = 0;
    pub min_y: u32 = 0;
    pub max_x: u32 = 0;
    pub max_y: u32 = 0;
    pub wrapped_seam: bool = false;
    pub painted_pixels: u64 = 0;
    pub coverage_ratio: f64 = 0.0;
    pub empty: bool = true;
}

fn clampU8FromF64(v: f64): u8 {
    if (v <= 0.0) return 0;
    if (v >= 255.0) return 255;
    return (@round(v)) as u8;
}

fn sortF64Ascending(vals: []f64) {
    let i: usize = 1;
    while (i < vals.len) : (i += 1) {
        const key = vals[i];
        let j = i;
        while (j > 0 && vals[j - 1] > key) {
            vals[j] = vals[j - 1];
            j -= 1;
        }
        vals[j] = key;
    }
}

fn applyBrushPixel(buf: []u8, idx: usize, c_vec: Vec3, pv: Vec3, r_rad: f64, inner_rad: f64, erase: bool) {
    const ang = std.math.acos(clampF64(c_vec.dot(pv), -1.0, 1.0));
    if (ang > r_rad) return;
    const alpha = if (ang <= inner_rad || r_rad <= inner_rad + 1e-9) 1.0 else (1.0 - (ang - inner_rad) / (r_rad - inner_rad));
    const byte_val = clampU8FromF64(alpha * 255.0);
    if (erase) {
        buf[idx] = clampU8FromF64((buf[idx] as f64) * (1.0 - alpha));
    } else if (byte_val > buf[idx]) {
        buf[idx] = byte_val;
    }
}

pub struct MaskCanvas {
    pub width: u32 = 0;
    pub height: u32 = 0;
    pixels: OwnedBytes,

    pub static fn init(alloc: std.mem.Allocator, width: u32, height: u32): HotspotError!MaskCanvas {
        if (width == 0 || height == 0) return HotspotError.InvalidDimensions;
        const total = (width as usize) * (height as usize);
        let pixels = OwnedBytes.init(alloc);
        pixels.reserve(total) catch return HotspotError.OutOfMemory;
        let i: usize = 0;
        while (i < total) : (i += 1) pushByte(*pixels, 0)?;
        return MaskCanvas{ width: width, height: height, pixels: move pixels };
    }

    pub fn clear(*_) { @memset(_.pixels.asMutSlice(), 0); }
    pub fn fillValue(*_, val: u8) { @memset(_.pixels.asMutSlice(), val); }
    pub fn asBytes(): []const u8 { return _.pixels.asSlice(); }

    pub fn getPixel(x: i32, y: i32): u8 {
        if (_.width == 0 || _.height == 0) return 0;
        const wx = (@mod(x as i64, _.width as i64)) as usize;
        const h_i64 = _.height as i64;
        const cy = (if (y < 0) 0 else if ((y as i64) >= h_i64) (h_i64 - 1) else (y as i64)) as usize;
        return _.pixels.asSlice()[cy * (_.width as usize) + wx];
    }

    pub fn setPixel(*_, x: i32, y: i32, val: u8) {
        if (_.width == 0 || _.height == 0) return;
        const wx = (@mod(x as i64, _.width as i64)) as usize;
        const h_i64 = _.height as i64;
        const cy = (if (y < 0) 0 else if ((y as i64) >= h_i64) (h_i64 - 1) else (y as i64)) as usize;
        let s = _.pixels.asMutSlice();
        s[cy * (_.width as usize) + wx] = val;
    }

    /// Geodesic spherical brush wrapping cleanly across u=0/u=1 seam.
    pub fn paintBrushUv(*_, center: UvCoord, radius_deg: f64, hardness: f64, erase: bool) {
        if (_.width == 0 || _.height == 0 || radius_deg <= 0.0) return;
        const c_uv = UvCoord.init(center.u, center.v);
        const c_vec = equirectUvToVec3(c_uv);
        const r_rad = clampF64(radius_deg, 0.05, 180.0) * DEG_TO_RAD;
        const inner_rad = r_rad * clampF64(hardness, 0.0, 1.0);
        const fw = _.width as f64;
        const fh = _.height as f64;
        const dv = r_rad / PI;
        const y_min_f = @floor((c_uv.v - dv) * fh);
        const y_max_f = @floor((c_uv.v + dv) * fh) + 1.0;
        const y_min = if (y_min_f < 0.0) 0 else (y_min_f as u32);
        const y_max = if (y_max_f >= fh) (_.height - 1) else (y_max_f as u32);
        const cx_px = @floor(c_uv.u * fw) as i64;
        const w_i64 = _.width as i64;
        const w_usize = _.width as usize;
        let buf = _.pixels.asMutSlice();

        let py: u32 = y_min;
        while (py <= y_max) : (py += 1) {
            const theta = (((py as f64) + 0.5) / fh) * PI;
            const sin_t = std.math.sin(theta);
            const cos_t = std.math.cos(theta);
            const row_off = (py as usize) * w_usize;
            let half_cols: i64 = ((_.width / 2) as i64) + 1;
            if (sin_t > 1e-4) {
                const du = (r_rad / (TWO_PI * sin_t)) + (2.0 / fw);
                if (du < 0.5) half_cols = (@floor(du * fw) as i64) + 2;
            }
            const full_row = half_cols * 2 + 1 >= w_i64;
            const start_dx: i64 = if (full_row) 0 else -half_cols;
            const end_dx: i64 = if (full_row) (w_i64 - 1) else half_cols;
            const base_x: i64 = if (full_row) 0 else cx_px;
            let dx: i64 = start_dx;
            while (dx <= end_dx) : (dx += 1) {
                const wx = (@mod(base_x + dx, w_i64)) as usize;
                const phi = (((wx as f64) + 0.5) / fw) * TWO_PI;
                const pv = Vec3{ x: -std.math.cos(phi) * sin_t, y: cos_t, z: -std.math.sin(phi) * sin_t };
                applyBrushPixel(buf, row_off + wx, c_vec, pv, r_rad, inner_rad, erase);
            }
        }
    }

    /// Geodesic stroke along shortest spherical arc between p0 and p1 (seam-safe).
    pub fn paintStrokeUv(*_, p0: UvCoord, p1: UvCoord, radius_deg: f64, hardness: f64, erase: bool) {
        const v0 = equirectUvToVec3(p0);
        const v1 = equirectUvToVec3(p1);
        const step_deg = if (radius_deg > 1.0) (radius_deg * 0.35) else 0.5;
        let steps: u32 = (@floor(v0.angleToDeg(v1) / step_deg) as u32) + 1;
        if (steps < 1) steps = 1;
        if (steps > 256) steps = 256;
        let i: u32 = 0;
        while (i <= steps) : (i += 1) {
            const t = (i as f64) / (steps as f64);
            _.paintBrushUv(vec3ToEquirectUv(v0.lerp(v1, t).normalize()), radius_deg, hardness, erase);
        }
    }

    /// Seam-safe equirectangular polygon rasterizer wrapping across u=0/u=1.
    pub fn paintPolygonUv(*_, alloc: std.mem.Allocator, vertices: []const UvCoord, erase: bool): HotspotError!void {
        if (vertices.len < 3) return HotspotError.InvalidPolygon;
        if (_.width == 0 || _.height == 0) return HotspotError.InvalidDimensions;

        let unwrap_u = ManagedVec<f64>.init(alloc);
        let unwrap_v = ManagedVec<f64>.init(alloc);
        unwrap_u.reserve(vertices.len) catch return HotspotError.OutOfMemory;
        unwrap_v.reserve(vertices.len) catch return HotspotError.OutOfMemory;

        let prev_u = wrapUnit(vertices[0].u);
        let min_v = clampF64(vertices[0].v, 0.0, 1.0);
        let max_v = min_v;
        unwrap_u.push(prev_u) catch return HotspotError.OutOfMemory;
        unwrap_v.push(min_v) catch return HotspotError.OutOfMemory;

        let idx: usize = 1;
        while (idx < vertices.len) : (idx += 1) {
            let du = wrapUnit(vertices[idx].u) - wrapUnit(prev_u);
            if (du > 0.5) du -= 1.0;
            if (du < -0.5) du += 1.0;
            prev_u += du;
            const vv = clampF64(vertices[idx].v, 0.0, 1.0);
            if (vv < min_v) min_v = vv;
            if (vv > max_v) max_v = vv;
            unwrap_u.push(prev_u) catch return HotspotError.OutOfMemory;
            unwrap_v.push(vv) catch return HotspotError.OutOfMemory;
        }

        const us = unwrap_u.asSlice();
        const vs = unwrap_v.asSlice();
        const fw = _.width as f64;
        const fh = _.height as f64;
        const w_i64 = _.width as i64;
        const w_usize = _.width as usize;
        const y_start = if (@floor(min_v * fh) < 0.0) 0 else (@floor(min_v * fh) as u32);
        const y_end = if (@floor(max_v * fh) + 1.0 >= fh) (_.height - 1) else ((@floor(max_v * fh) + 1.0) as u32);

        let hits = ManagedVec<f64>.init(alloc);
        let buf = _.pixels.asMutSlice();
        const fill_byte: u8 = if (erase) 0 else 255;

        let py: u32 = y_start;
        while (py <= y_end) : (py += 1) {
            const scan_v = ((py as f64) + 0.5) / fh;
            hits.clearRetainingCapacity();
            let i: usize = 0;
            while (i < us.len) : (i += 1) {
                const j = if (i + 1 < us.len) (i + 1) else 0;
                const v0 = vs[i];
                const v1 = vs[j];
                if ((v0 <= scan_v && v1 > scan_v) || (v1 <= scan_v && v0 > scan_v)) {
                    const t = (scan_v - v0) / (v1 - v0);
                    let u_hit = us[i] + t * (us[j] - us[i]);
                    if (j == 0) {
                        let closing_du = us[0] - us[i];
                        if (closing_du > 0.5) closing_du -= 1.0;
                        if (closing_du < -0.5) closing_du += 1.0;
                        u_hit = us[i] + t * closing_du;
                    }
                    hits.push(u_hit) catch return HotspotError.OutOfMemory;
                }
            }
            if (hits.length() < 2) continue;
            sortF64Ascending(hits.asMutSlice());
            const hs = hits.asSlice();
            const row_off = (py as usize) * w_usize;
            let k: usize = 0;
            while (k + 1 < hs.len) : (k += 2) {
                let x = @floor(hs[k] * fw) as i64;
                const x1 = @floor(hs[k + 1] * fw) as i64;
                while (x <= x1) : (x += 1) {
                    buf[row_off + ((@mod(x, w_i64)) as usize)] = fill_byte;
                }
            }
        }
    }

    /// Seam-safe separable feathering blur (wraps X across u=0/u=1, clamps Y).
    pub fn feather(*_, alloc: std.mem.Allocator, radius_px: u32): HotspotError!void {
        if (radius_px == 0 || _.width == 0 || _.height == 0) return;
        const w = _.width as usize;
        const h = _.height as usize;
        const total = w * h;
        const rad = radius_px as i64;
        const win = (radius_px * 2 + 1) as f64;
        const w_i64 = _.width as i64;
        const h_i64 = _.height as i64;

        let tmp = OwnedBytes.init(alloc);
        tmp.reserve(total) catch return HotspotError.OutOfMemory;
        let z: usize = 0;
        while (z < total) : (z += 1) pushByte(*tmp, 0)?;

        let dst_tmp = tmp.asMutSlice();
        let src_buf = _.pixels.asMutSlice();

        let y: usize = 0;
        while (y < h) : (y += 1) {
            const row = y * w;
            let x: i64 = 0;
            while (x < w_i64) : (x += 1) {
                let sum: u32 = 0;
                let dx: i64 = -rad;
                while (dx <= rad) : (dx += 1) sum += src_buf[row + ((@mod(x + dx, w_i64)) as usize)] as u32;
                dst_tmp[row + (x as usize)] = clampU8FromF64((sum as f64) / win);
            }
        }

        let y2: i64 = 0;
        while (y2 < h_i64) : (y2 += 1) {
            const row_out = (y2 as usize) * w;
            let x2: usize = 0;
            while (x2 < w) : (x2 += 1) {
                let sum: u32 = 0;
                let dy: i64 = -rad;
                while (dy <= rad) : (dy += 1) {
                    const cy = (if (y2 + dy < 0) 0 else if (y2 + dy >= h_i64) (h_i64 - 1) else (y2 + dy)) as usize;
                    sum += dst_tmp[cy * w + x2] as u32;
                }
                src_buf[row_out + x2] = clampU8FromF64((sum as f64) / win);
            }
        }
    }

    pub fn exportBinaryMask(alloc: std.mem.Allocator, threshold: u8): HotspotError!OwnedBytes {
        const s = _.pixels.asSlice();
        let out = OwnedBytes.init(alloc);
        out.reserve(s.len) catch return HotspotError.OutOfMemory;
        let i: usize = 0;
        while (i < s.len) : (i += 1) pushByte(*out, if (s[i] >= threshold) 255 else 0)?;
        return out;
    }

    pub fn exportFeatheredMask(alloc: std.mem.Allocator, radius_px: u32): HotspotError!OwnedBytes {
        let copy = MaskCanvas.init(alloc, _.width, _.height)?;
        @memcpy(copy.pixels.asMutSlice(), _.pixels.asSlice());
        copy.feather(alloc, radius_px)?;
        let out = OwnedBytes.init(alloc);
        pushSlice(*out, copy.asBytes())?;
        return out;
    }

    /// Computes seam-aware bounding box and coverage ratio of painted mask pixels (`>= threshold`).
    pub fn computeBounds(alloc: std.mem.Allocator, threshold: u8): HotspotError!MaskBounds {
        if (_.width == 0 || _.height == 0) return MaskBounds{};
        const w = _.width as usize;
        const h = _.height as usize;
        const s = _.pixels.asSlice();

        let col_used = OwnedBytes.init(alloc);
        col_used.reserve(w) catch return HotspotError.OutOfMemory;
        let c: usize = 0;
        while (c < w) : (c += 1) pushByte(*col_used, 0)?;
        let col_slice = col_used.asMutSlice();

        let min_y: u32 = _.height;
        let max_y: u32 = 0;
        let painted: u64 = 0;
        let y: u32 = 0;
        while (y < _.height) : (y += 1) {
            const row = (y as usize) * w;
            let x: u32 = 0;
            while (x < _.width) : (x += 1) {
                if (s[row + (x as usize)] >= threshold) {
                    painted += 1;
                    if (y < min_y) min_y = y;
                    if (y > max_y) max_y = y;
                    col_slice[x as usize] = 1;
                }
            }
        }
        if (painted == 0) return MaskBounds{ empty: true };

        let best_gap_len: usize = 0;
        let best_gap_start: usize = 0;
        let cur_gap_len: usize = 0;
        let cur_gap_start: usize = 0;
        let step: usize = 0;
        while (step < w * 2) : (step += 1) {
            const col = step % w;
            if (col_slice[col] == 0) {
                if (cur_gap_len == 0) cur_gap_start = col;
                cur_gap_len += 1;
                if (cur_gap_len > best_gap_len && cur_gap_len <= w) {
                    best_gap_len = cur_gap_len;
                    best_gap_start = cur_gap_start;
                }
            } else {
                cur_gap_len = 0;
            }
        }

        let min_x: u32 = 0;
        let max_x: u32 = _.width - 1;
        let wrapped = false;
        if (best_gap_len > 0 && best_gap_len < w) {
            min_x = ((best_gap_start + best_gap_len) % w) as u32;
            max_x = ((best_gap_start + w - 1) % w) as u32;
            wrapped = min_x > max_x;
        } else if (col_slice[0] == 1 && col_slice[w - 1] == 1) {
            wrapped = true;
        }

        return MaskBounds{
            min_x: min_x,
            min_y: min_y,
            max_x: max_x,
            max_y: max_y,
            wrapped_seam: wrapped,
            painted_pixels: painted,
            coverage_ratio: (painted as f64) / ((w as f64) * (h as f64)),
            empty: false,
        };
    }

    pub fn deinit(*_) { _.~init(); }

    ~init() {
        _.pixels.~init();
        _.width = 0;
        _.height = 0;
    }
}

// ============================================================================
// Multi-Scene 360-Degree Tour Graph
// ============================================================================

pub struct TourEdge {
    pub from_scene_idx: usize = 0;
    pub to_scene_idx: usize = 0;
    pub yaw_deg: f64 = 0.0;
    pub pitch_deg: f64 = 0.0;
    hotspot_id_span: StrSpan = StrSpan{},
}

struct TourSceneRecord {
    id_span: StrSpan = StrSpan{},
    title_zh_span: StrSpan = StrSpan{},
    title_en_span: StrSpan = StrSpan{},
    pano_uri_span: StrSpan = StrSpan{},
    init_yaw_deg: f64 = 0.0,
    init_pitch_deg: f64 = -3.0,
    init_fov_deg: f64 = 72.0,
}

struct TourHotspotRecord {
    scene_idx: usize = 0,
    rec: HotspotRecord = HotspotRecord{},
}

pub struct TourGraph {
    strings: OwnedBytes,
    scenes: ManagedVec<TourSceneRecord>,
    hotspots: ManagedVec<TourHotspotRecord>,
    edges: ManagedVec<TourEdge>,
    scene_by_id: ManagedStringMap<usize>,
    history: ManagedVec<usize>,
    current_idx: usize? = null,

    pub static fn init(alloc: std.mem.Allocator): TourGraph {
        return TourGraph{
            strings: OwnedBytes.init(alloc), scenes: ManagedVec<TourSceneRecord>.init(alloc),
            hotspots: ManagedVec<TourHotspotRecord>.init(alloc), edges: ManagedVec<TourEdge>.init(alloc),
            scene_by_id: ManagedStringMap<usize>.init(alloc), history: ManagedVec<usize>.init(alloc),
            current_idx: null,
        };
    }

    pub fn sceneCount(): usize { return _.scenes.length(); }
    pub fn edgeCount(): usize { return _.edges.length(); }
    pub fn findSceneIndex(scene_id: []const u8): usize? { return _.scene_by_id.get(scene_id); }
    pub fn sceneIdAt(idx: usize): ([]const u8)? { if (sc := _.scenes.get(idx)) return poolSlice(_.strings.asSlice(), sc.id_span); return null; }
    pub fn sceneTitleAt(idx: usize, is_zh: bool): ([]const u8)? {
        if (sc := _.scenes.get(idx)) {
            const buf = _.strings.asSlice();
            return if (is_zh) poolSlice(buf, sc.title_zh_span) else poolSlice(buf, sc.title_en_span);
        }
        return null;
    }
    pub fn currentSceneId(): ([]const u8)? { if (idx := _.current_idx) return _.sceneIdAt(idx); return null; }

    fn rebuildEdges(*_): HotspotError!void {
        _.edges.clearRetainingCapacity();
        const buf = _.strings.asSlice();
        const hs_list = _.hotspots.asSlice();
        let i: usize = 0;
        while (i < hs_list.len) : (i += 1) {
            const item = hs_list[i];
            if (!item.rec.enabled || item.rec.kind != HotspotKind.Navigation) continue;
            const target_id = poolSlice(buf, item.rec.target_span);
            if (target_id.len == 0) continue;
            if (dst_idx := _.scene_by_id.get(target_id)) {
                _.edges.push(TourEdge{
                    from_scene_idx: item.scene_idx,
                    to_scene_idx: dst_idx,
                    yaw_deg: item.rec.yaw_deg,
                    pitch_deg: item.rec.pitch_deg,
                    hotspot_id_span: item.rec.id_span,
                }) catch return HotspotError.OutOfMemory;
            }
        }
    }

    pub fn addScene(*_, scene: &PanoScene): HotspotError!usize {
        const sid = scene.id();
        if (_.scene_by_id.contains(sid)) return HotspotError.DuplicateId;
        const s_idx = _.scenes.length();
        const rec = TourSceneRecord{
            id_span: poolPush(*_.strings, sid)?, title_zh_span: poolPush(*_.strings, scene.titleZh())?,
            title_en_span: poolPush(*_.strings, scene.titleEn())?, pano_uri_span: poolPush(*_.strings, scene.panoUri())?,
            init_yaw_deg: scene.init_yaw_deg, init_pitch_deg: scene.init_pitch_deg, init_fov_deg: scene.init_fov_deg,
        };
        _.scenes.push(rec) catch return HotspotError.OutOfMemory;
        _.scene_by_id.put(sid, s_idx) catch return HotspotError.OutOfMemory;
        if (_.current_idx == null) _.current_idx = s_idx;

        const count = scene.hotspotCount();
        let i: usize = 0;
        while (i < count) : (i += 1) {
            if (hs := scene.getHotspot(i)) {
                const hrec = HotspotRecord{
                    id_span: poolPush(*_.strings, hs.id)?, kind: hs.kind, yaw_deg: hs.yaw_deg, pitch_deg: hs.pitch_deg,
                    radius_deg: hs.radius_deg, target_span: poolPush(*_.strings, hs.target_scene_id)?,
                    label_zh_span: poolPush(*_.strings, hs.label_zh)?, label_en_span: poolPush(*_.strings, hs.label_en)?,
                    sku_span: poolPush(*_.strings, hs.product_sku)?, payload_span: poolPush(*_.strings, hs.payload_json)?,
                    enabled: hs.enabled,
                };
                _.hotspots.push(TourHotspotRecord{ scene_idx: s_idx, rec: hrec }) catch return HotspotError.OutOfMemory;
            }
        }
        _.rebuildEdges()?;
        return s_idx;
    }

    pub fn setCurrentScene(*_, scene_id: []const u8): HotspotError!void {
        const idx = _.scene_by_id.get(scene_id) orelse return HotspotError.NotFound;
        if (prev := _.current_idx) {
            if (prev != idx) _.history.push(prev) catch return HotspotError.OutOfMemory;
        }
        _.current_idx = idx;
    }

    pub fn navigateViaHotspot(*_, hotspot_id: []const u8): HotspotError![]const u8 {
        const cur = _.current_idx orelse return HotspotError.NotFound;
        const buf = _.strings.asSlice();
        const hs_list = _.hotspots.asSlice();
        let i: usize = 0;
        while (i < hs_list.len) : (i += 1) {
            const item = hs_list[i];
            if (item.scene_idx != cur || !item.rec.enabled) continue;
            if (std.mem.eql(u8, poolSlice(buf, item.rec.id_span), hotspot_id)) {
                const target = poolSlice(buf, item.rec.target_span);
                const dst = _.scene_by_id.get(target) orelse return HotspotError.NotFound;
                _.history.push(cur) catch return HotspotError.OutOfMemory;
                _.current_idx = dst;
                return _.sceneIdAt(dst) orelse "";
            }
        }
        return HotspotError.NotFound;
    }

    pub fn goBack(*_): ([]const u8)? {
        if (prev := _.history.pop()) {
            _.current_idx = prev;
            return _.sceneIdAt(prev);
        }
        return null;
    }

    pub fn shortestPath(alloc: std.mem.Allocator, start_scene_id: []const u8, goal_scene_id: []const u8): HotspotError!ManagedVec<usize> {
        const start_idx = _.scene_by_id.get(start_scene_id) orelse return HotspotError.NotFound;
        const goal_idx = _.scene_by_id.get(goal_scene_id) orelse return HotspotError.NotFound;
        const n = _.scenes.length();

        let visited = OwnedBytes.init(alloc);
        let parent = ManagedVec<usize>.init(alloc);
        let queue = ManagedVec<usize>.init(alloc);
        visited.reserve(n) catch return HotspotError.OutOfMemory;
        parent.reserve(n) catch return HotspotError.OutOfMemory;
        let i: usize = 0;
        while (i < n) : (i += 1) {
            pushByte(*visited, 0)?;
            parent.push(n) catch return HotspotError.OutOfMemory;
        }

        let vis_mut = visited.asMutSlice();
        let par_mut = parent.asMutSlice();
        vis_mut[start_idx] = 1;
        queue.push(start_idx) catch return HotspotError.OutOfMemory;

        let head: usize = 0;
        let found = false;
        const edge_slice = _.edges.asSlice();
        while (head < queue.length()) : (head += 1) {
            const u = queue.asSlice()[head];
            if (u == goal_idx) { found = true; break; }
            let e: usize = 0;
            while (e < edge_slice.len) : (e += 1) {
                if (edge_slice[e].from_scene_idx == u) {
                    const v = edge_slice[e].to_scene_idx;
                    if (vis_mut[v] == 0) {
                        vis_mut[v] = 1;
                        par_mut[v] = u;
                        queue.push(v) catch return HotspotError.OutOfMemory;
                    }
                }
            }
        }
        if (!found) return HotspotError.NotFound;

        let rev = ManagedVec<usize>.init(alloc);
        let cur = goal_idx;
        while (true) {
            rev.push(cur) catch return HotspotError.OutOfMemory;
            if (cur == start_idx) break;
            cur = par_mut[cur];
        }

        let path = ManagedVec<usize>.init(alloc);
        path.reserve(rev.length()) catch return HotspotError.OutOfMemory;
        let k = rev.length();
        while (k > 0) {
            k -= 1;
            path.push(rev.asSlice()[k]) catch return HotspotError.OutOfMemory;
        }
        return path;
    }

    pub fn exportJson(alloc: std.mem.Allocator): HotspotError!OwnedBytes {
        let out = OwnedBytes.init(alloc);
        const buf = _.strings.asSlice();
        pushSlice(*out, "{\"current_scene\":")?;
        appendJsonStr(*out, _.currentSceneId() orelse "")?;
        pushSlice(*out, ",\"scenes\":[")?;

        const sc_list = _.scenes.asSlice();
        const hs_list = _.hotspots.asSlice();
        let s: usize = 0;
        while (s < sc_list.len) : (s += 1) {
            if (s > 0) pushByte(*out, ',')?;
            const sc = sc_list[s];
            appendSceneHeaderJson(
                *out,
                poolSlice(buf, sc.id_span),
                poolSlice(buf, sc.title_zh_span),
                poolSlice(buf, sc.title_en_span),
                poolSlice(buf, sc.pano_uri_span),
                sc.init_yaw_deg,
                sc.init_pitch_deg,
                sc.init_fov_deg,
            )?;
            let first_h = true;
            let h: usize = 0;
            while (h < hs_list.len) : (h += 1) {
                if (hs_list[h].scene_idx != s) continue;
                if (!first_h) pushByte(*out, ',')?;
                first_h = false;
                appendHotspotJson(*out, buf, hs_list[h].rec)?;
            }
            pushSlice(*out, "]}")?;
        }
        pushSlice(*out, "]}")?;
        return out;
    }

    pub static fn importJson(alloc: std.mem.Allocator, json_bytes: []const u8): HotspotError!TourGraph {
        let cur = JsonCursor{ src: json_bytes, pos: 0 };
        let graph = TourGraph.init(alloc);
        let key_buf = OwnedBytes.init(alloc);
        let val_buf = OwnedBytes.init(alloc);
        let current_scene = OwnedBytes.init(alloc);

        cur.expectByte('{')?;
        if (cur.peek() != '}') {
            while (true) {
                cur.parseString(*key_buf)?;
                cur.expectByte(':')?;
                const key = key_buf.asSlice();
                if (std.mem.eql(u8, key, "current_scene")) {
                    cur.parseString(*current_scene)?;
                } else if (std.mem.eql(u8, key, "scenes")) {
                    cur.expectByte('[')?;
                    if (cur.peek() != ']') {
                        while (true) {
                            let scene = PanoScene.parseSceneFromCursor(alloc, *cur)?;
                            * = graph.addScene(&scene)?;
                            scene.deinit();
                            const na = cur.peek() orelse return HotspotError.InvalidJson;
                            if (na == ',') { cur.pos += 1; } else if (na == ']') { break; } else return HotspotError.InvalidJson;
                        }
                    }
                    cur.expectByte(']')?;
                } else {
                    cur.skipValue(*val_buf)?;
                }
                const next = cur.peek() orelse return HotspotError.InvalidJson;
                if (next == ',') { cur.pos += 1; } else if (next == '}') { break; } else return HotspotError.InvalidJson;
            }
        }
        cur.expectByte('}')?;

        if (current_scene.length() > 0) {
            if (idx := graph.findSceneIndex(current_scene.asSlice())) graph.current_idx = idx;
        }
        return graph;
    }

    pub fn deinit(*_) { _.~init(); }
    ~init() { _.strings.~init(); _.scenes.~init(); _.hotspots.~init(); _.edges.~init(); _.scene_by_id.~init(); _.history.~init(); _.current_idx = null; }
}
