// @agent/browser/semanticDom — Semantic DOM/AXTree Pruning, Set-of-Mark (SoM)
// Annotation & Multi-Signal Self-Healing Element Locator Engine.
//
// Designed for CapFlow & CapSurf headless agent pipelines:
//   1. Geometric visibility, min-box, viewport culling & z-index/paint-order occlusion pruning
//   2. Compact sequential Set-of-Mark (`1..N`) annotation & budgeted LLM tree projection
//   3. Stagehand / Browser-Use grade multi-signal locator self-healing across UI redesigns
//
// 100% Pure-CP, Zero-FFI, Zero `unsafe`, Strict-RAII (`~init()` / `deinit()`), 0 leaks.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";

pub const DEFAULT_MIN_BOX_PX: f32 = 2.0;
pub const DEFAULT_OCCLUSION_THRESHOLD: f32 = 0.85;
pub const DEFAULT_MAX_TEXT_LEN: usize = 120;
pub const DEFAULT_MAX_OUTPUT_NODES: usize = 256;
pub const MAX_HEAL_CONFIDENCE_BPS: u16 = 10_000;

// Bitmask flags for `HealedCandidate.matched_signals`.
pub const SIGNAL_TEST_ID: u8 = 1 << 0;
pub const SIGNAL_CSS_SELECTOR: u8 = 1 << 1;
pub const SIGNAL_ROLE_TAG: u8 = 1 << 2;
pub const SIGNAL_TEXT_LABEL: u8 = 1 << 3;
pub const SIGNAL_ANCESTOR_PATH: u8 = 1 << 4;
pub const SIGNAL_SPATIAL_PROXIMITY: u8 = 1 << 5;

const TOKEN_FNV_OFFSET: u64 = 0xcbf29ce484222325;
const TOKEN_FNV_PRIME: u64 = 0x100000001b3;
const MAX_TOKEN_SET: usize = 64;

pub err SemanticDomError {
    OutOfMemory,
    InvalidConfig,
}

// ============================================================================
// 1. Input Geometry & Raw DOM Element Model
// ============================================================================

pub struct DomRect {
    pub x: f32 = 0.0,
    pub y: f32 = 0.0,
    pub width: f32 = 0.0,
    pub height: f32 = 0.0,

    pub fn right(): f32 {
        return _.x + _.width;
    }

    pub fn bottom(): f32 {
        return _.y + _.height;
    }

    pub fn area(): f32 {
        if (_.width <= 0.0 || _.height <= 0.0) return 0.0;
        return _.width * _.height;
    }

    pub fn centerX(): f32 {
        return _.x + _.width * 0.5;
    }

    pub fn centerY(): f32 {
        return _.y + _.height * 0.5;
    }

    pub fn containsPoint(px: f32, py: f32): bool {
        if (_.width <= 0.0 || _.height <= 0.0) return false;
        return px >= _.x && px <= (_.x + _.width) && py >= _.y && py <= (_.y + _.height);
    }

    pub fn intersectionArea(other: DomRect): f32 {
        if (_.width <= 0.0 || _.height <= 0.0 || other.width <= 0.0 || other.height <= 0.0) {
            return 0.0;
        }
        const x1 = if (_.x > other.x) _.x else other.x;
        const y1 = if (_.y > other.y) _.y else other.y;
        const rx_a = _.x + _.width;
        const rx_b = other.x + other.width;
        const x2 = if (rx_a < rx_b) rx_a else rx_b;
        const by_a = _.y + _.height;
        const by_b = other.y + other.height;
        const y2 = if (by_a < by_b) by_a else by_b;
        if (x2 <= x1 || y2 <= y1) return 0.0;
        return (x2 - x1) * (y2 - y1);
    }

    pub fn intersects(other: DomRect): bool {
        return _.intersectionArea(other) > 0.0;
    }

    pub fn overlapRatio(cover: DomRect): f32 {
        const self_area = _.area();
        if (self_area <= 0.0) return 0.0;
        const ratio = _.intersectionArea(cover) / self_area;
        if (ratio < 0.0) return 0.0;
        if (ratio > 1.0) return 1.0;
        return ratio;
    }

    pub fn iou(other: DomRect): f32 {
        const inter = _.intersectionArea(other);
        if (inter <= 0.0) return 0.0;
        const union_area = _.area() + other.area() - inter;
        if (union_area <= 0.0) return 0.0;
        const r = inter / union_area;
        if (r > 1.0) return 1.0;
        return r;
    }

    pub fn centerDistance(other: DomRect): f32 {
        const dx = _.centerX() - other.centerX();
        const dy = _.centerY() - other.centerY();
        return std.math.sqrt(dx * dx + dy * dy);
    }
}

pub struct PruneConfig {
    pub viewport: DomRect = DomRect { x: 0.0, y: 0.0, width: 1280.0, height: 800.0 },
    pub min_box_px: f32 = DEFAULT_MIN_BOX_PX,
    pub occlusion_threshold: f32 = DEFAULT_OCCLUSION_THRESHOLD,
    pub max_text_len: usize = DEFAULT_MAX_TEXT_LEN,
    pub include_non_interactive_headings: bool = true,
    pub max_output_nodes: usize = DEFAULT_MAX_OUTPUT_NODES,

    pub fn validate(): void! {
        if (_.viewport.width <= 0.0 || _.viewport.height <= 0.0) {
            return SemanticDomError.InvalidConfig;
        }
        if (_.min_box_px < 0.0 || _.occlusion_threshold <= 0.0 || _.occlusion_threshold > 1.0) {
            return SemanticDomError.InvalidConfig;
        }
    }
}

pub struct RawDomElement {
    pub node_id: u32 = 0,
    pub tag: []const u8 = "",
    pub role: []const u8 = "",
    pub text: []const u8 = "",
    pub aria_label: []const u8 = "",
    pub test_id: []const u8 = "",
    pub href: []const u8 = "",
    pub css_selector: []const u8 = "",
    pub ancestor_path: []const u8 = "",
    pub bounds: DomRect = DomRect {},
    pub z_index: i32 = 0,
    pub visible: bool = true,
    pub interactive: bool = false,
    pub disabled: bool = false,
    pub depth: u16 = 0,
}

// ============================================================================
// 2. Semantic Snapshot & Set-of-Mark Models
// ============================================================================

pub struct SemanticNode {
    pub mark_id: u32 = 0,
    pub node_id: u32 = 0,
    pub tag: []const u8 = "",
    pub role: []const u8 = "",
    pub label: []const u8 = "",
    pub text: []const u8 = "",
    pub aria_label: []const u8 = "",
    pub test_id: []const u8 = "",
    pub href: []const u8 = "",
    pub css_selector: []const u8 = "",
    pub ancestor_path: []const u8 = "",
    pub bounds: DomRect = DomRect {},
    pub z_index: i32 = 0,
    pub interactive: bool = false,
    pub disabled: bool = false,
    pub depth: u16 = 0,
}

pub struct SomAnnotation {
    pub mark_id: u32 = 0,
    pub node_id: u32 = 0,
    pub center_x: f32 = 0.0,
    pub center_y: f32 = 0.0,
    pub bounds: DomRect = DomRect {},
    pub role: []const u8 = "",
    pub label: []const u8 = "",
    pub css_selector: []const u8 = "",
}

pub struct SemanticSnapshot {
    pub nodes: ManagedVec<SemanticNode>,
    pub som_boxes: ManagedVec<SomAnnotation>,
    pub raw_count: usize = 0,
    pub pruned_invisible: usize = 0,
    pub pruned_offscreen: usize = 0,
    pub pruned_occluded: usize = 0,
    pub kept_count: usize = 0,
    pub pruned_non_semantic: usize = 0,
    pub pruned_overflow: usize = 0,
    pub viewport: DomRect = DomRect {},
    string_pool: ManagedVec<OwnedBytes>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator, viewport: DomRect): SemanticSnapshot {
        return SemanticSnapshot {
            nodes: ManagedVec<SemanticNode>.init(alloc),
            som_boxes: ManagedVec<SomAnnotation>.init(alloc),
            viewport: viewport,
            string_pool: ManagedVec<OwnedBytes>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            let i: usize = 0;
            while (i < _.string_pool.items.len) : (i += 1) {
                _.string_pool.items[i].deinit();
            }
            _.string_pool.deinit();
            _.som_boxes.deinit();
            _.nodes.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn nodeCount(): usize {
        return _.nodes.items.len;
    }

    pub fn somCount(): usize {
        return _.som_boxes.items.len;
    }

    pub fn findByMarkId(mark_id: u32): SemanticNode? {
        if (mark_id == 0) return null;
        let i: usize = 0;
        while (i < _.nodes.items.len) : (i += 1) {
            if (_.nodes.items[i].mark_id == mark_id) return _.nodes.items[i];
        }
        return null;
    }

    pub fn findSomByMarkId(mark_id: u32): SomAnnotation? {
        if (mark_id == 0) return null;
        let i: usize = 0;
        while (i < _.som_boxes.items.len) : (i += 1) {
            if (_.som_boxes.items[i].mark_id == mark_id) return _.som_boxes.items[i];
        }
        return null;
    }
}

// ============================================================================
// 3. Self-Healing Locator Models
// ============================================================================

pub struct LocatorFingerprint {
    pub role: []const u8 = "",
    pub tag: []const u8 = "",
    pub text: []const u8 = "",
    pub aria_label: []const u8 = "",
    pub test_id: []const u8 = "",
    pub ancestor_path: []const u8 = "",
    pub css_selector: []const u8 = "",
    pub prev_bounds: DomRect = DomRect {},
}

pub struct HealedCandidate {
    pub mark_id: u32 = 0,
    pub node_id: u32 = 0,
    pub confidence_bps: u16 = 0,
    pub matched_signals: u8 = 0,
    pub css_selector: OwnedBytes,
    pub reason: OwnedBytes,
    active: bool = true,

    ~init() {
        if (_.active) {
            _.css_selector.deinit();
            _.reason.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn cssSelector(): []const u8 {
        return _.css_selector.asSlice();
    }

    pub fn reasonText(): []const u8 {
        return _.reason.asSlice();
    }

    pub fn matchedSignalCount(): u8 {
        return @popCount(_.matched_signals);
    }
}

// ============================================================================
// 4. Internal ASCII, Geometry & Tokenization Helpers
// ============================================================================

fn toLowerAscii(c: u8): u8 {
    if (c >= 'A' && c <= 'Z') return c + 32;
    return c;
}

fn isAsciiSpace(c: u8): bool {
    return c == ' ' || c == '\t' || c == '\r' || c == '\n';
}

fn isAsciiAlnum(c: u8): bool {
    return (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') || (c >= '0' && c <= '9');
}

fn trimAscii(src: []const u8): []const u8 {
    return std.mem.trim(u8, src, " \t\r\n");
}

fn eqlIgnoreCase(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (toLowerAscii(a[i]) != toLowerAscii(b[i])) return false;
    }
    return true;
}

fn roundToI32(v: f32): i32 {
    return @intFromFloat(@round(v));
}

fn isHeadingNode(raw: RawDomElement): bool {
    const r = trimAscii(raw.role);
    if (eqlIgnoreCase(r, "heading")) return true;
    const t = trimAscii(raw.tag);
    if (t.len == 2 && toLowerAscii(t[0]) == 'h' && t[1] >= '1' && t[1] <= '6') {
        return true;
    }
    return false;
}

fn internRawString(
    alloc: std.mem.Allocator,
    pool: *ManagedVec<OwnedBytes>,
    src: []const u8,
): SemanticDomError![]const u8 {
    const trimmed = trimAscii(src);
    if (trimmed.len == 0) return "";
    pool.reserve(1) catch return SemanticDomError.OutOfMemory;
    let owned = OwnedBytes.fromSlice(alloc, trimmed) catch return SemanticDomError.OutOfMemory;
    const view: []const u8 = owned.asSlice();
    pool.appendAssumeCapacity(move owned);
    return view;
}

/// Normalizes ASCII whitespace (collapsing runs to a single space, stripping quotes/newlines)
/// and enforces `max_len` truncation, interning the result into `pool`.
fn internNormalizedText(
    alloc: std.mem.Allocator,
    pool: *ManagedVec<OwnedBytes>,
    src: []const u8,
    max_len: usize,
): SemanticDomError![]const u8 {
    const trimmed = trimAscii(src);
    if (trimmed.len == 0) return "";
    pool.reserve(1) catch return SemanticDomError.OutOfMemory;

    let buf = OwnedBytes.init(alloc);
    errdefer buf.deinit();

    let prev_space = false;
    let i: usize = 0;
    while (i < trimmed.len) : (i += 1) {
        const ch = trimmed[i];
        if (isAsciiSpace(ch)) {
            if (!prev_space && !buf.isEmpty()) {
                buf.appendByte(' ') catch return SemanticDomError.OutOfMemory;
                prev_space = true;
            }
        } else {
            buf.appendByte(ch) catch return SemanticDomError.OutOfMemory;
            prev_space = false;
        }
    }

    // Trim trailing space if any
    if (buf.length() > 0 && buf.asSlice()[buf.length() - 1] == ' ') {
        buf.truncate(buf.length() - 1);
    }

    if (max_len > 0 && buf.length() > max_len) {
        if (max_len >= 4) {
            buf.truncate(max_len - 3);
            buf.appendSlice("...") catch return SemanticDomError.OutOfMemory;
        } else {
            buf.truncate(max_len);
        }
    }

    if (buf.isEmpty()) {
        buf.deinit();
        return "";
    }

    const view: []const u8 = buf.asSlice();
    pool.appendAssumeCapacity(move buf);
    return view;
}

fn isValidOccluder(elem: RawDomElement, cfg: PruneConfig): bool {
    if (!elem.visible) return false;
    if (elem.bounds.width <= 0.0 || elem.bounds.height <= 0.0) return false;
    if (elem.bounds.width < cfg.min_box_px || elem.bounds.height < cfg.min_box_px) return false;
    return true;
}

fn canOcclude(
    target: RawDomElement,
    target_idx: usize,
    desc_end: usize,
    cover: RawDomElement,
    cover_idx: usize,
    cfg: PruneConfig,
): bool {
    if (cover_idx == target_idx) return false;
    if (!isValidOccluder(cover, cfg)) return false;
    if (cover.z_index > target.z_index) return true;
    if (cover.z_index == target.z_index) {
        // Same stacking layer: later paint order occludes earlier,
        // except direct descendants inside the target element's own subtree.
        return cover_idx >= desc_end;
    }
    return false;
}

fn isNodeOccluded(raw_nodes: []const RawDomElement, idx: usize, cfg: PruneConfig): bool {
    const target = raw_nodes[idx];
    if (target.bounds.area() <= 0.0) return true;

    // Pre-order descendant span [idx + 1, desc_end) for hierarchical trees.
    let desc_end: usize = idx + 1;
    while (desc_end < raw_nodes.len && raw_nodes[desc_end].depth > target.depth) : (desc_end += 1) {}

    let partial_covers: usize = 0;
    let j: usize = 0;
    while (j < raw_nodes.len) : (j += 1) {
        const cover = raw_nodes[j];
        if (!canOcclude(target, idx, desc_end, cover, j, cfg)) continue;
        if (!target.bounds.intersects(cover.bounds)) continue;
        if (target.bounds.overlapRatio(cover.bounds) >= cfg.occlusion_threshold) {
            return true;
        }
        partial_covers += 1;
    }

    // Multi-occluder union coverage via 8x8 stratified sampling inside target bounds.
    if (partial_covers >= 2) {
        let covered_samples: u32 = 0;
        let gy: u32 = 0;
        while (gy < 8) : (gy += 1) {
            const fy: f32 = (@as(f32, @floatFromInt(gy)) + 0.5) / 8.0;
            const py: f32 = target.bounds.y + target.bounds.height * fy;
            let gx: u32 = 0;
            while (gx < 8) : (gx += 1) {
                const fx: f32 = (@as(f32, @floatFromInt(gx)) + 0.5) / 8.0;
                const px: f32 = target.bounds.x + target.bounds.width * fx;
                let k: usize = 0;
                while (k < raw_nodes.len) : (k += 1) {
                    const cover = raw_nodes[k];
                    if (!canOcclude(target, idx, desc_end, cover, k, cfg)) continue;
                    if (cover.bounds.containsPoint(px, py)) {
                        covered_samples += 1;
                        break;
                    }
                }
            }
        }
        const union_ratio: f32 = @as(f32, @floatFromInt(covered_samples)) / 64.0;
        if (union_ratio >= cfg.occlusion_threshold) return true;
    }

    return false;
}

// ============================================================================
// 5. DOM-to-LLM Semantic Pruning & Compact Tree Projection
// ============================================================================

/// Prunes raw DOM elements by visibility, minimum box size, viewport intersection,
/// and z-index/paint-order occlusion, assigning compact `1..N` Set-of-Mark IDs to
/// kept interactive elements.
pub fn pruneDomToSemanticSnapshot(
    alloc: std.mem.Allocator,
    raw_nodes: []const RawDomElement,
    cfg: PruneConfig,
): SemanticSnapshot! {
    cfg.validate()?;

    let snapshot = SemanticSnapshot.init(alloc, cfg.viewport);
    errdefer snapshot.deinit();
    snapshot.raw_count = raw_nodes.len;

    let next_mark_id: u32 = 1;
    let i: usize = 0;
    while (i < raw_nodes.len) : (i += 1) {
        const raw = raw_nodes[i];

        // 1. Visibility & minimum bounding-box filter
        if (
            !raw.visible
            || raw.bounds.width <= 0.0
            || raw.bounds.height <= 0.0
            || raw.bounds.width < cfg.min_box_px
            || raw.bounds.height < cfg.min_box_px
        ) {
            snapshot.pruned_invisible += 1;
            continue;
        }

        // 2. Viewport intersection filter
        if (!raw.bounds.intersects(cfg.viewport)) {
            snapshot.pruned_offscreen += 1;
            continue;
        }

        // 3. Higher z-index / later paint-order occlusion filter
        if (isNodeOccluded(raw_nodes, i, cfg)) {
            snapshot.pruned_occluded += 1;
            continue;
        }

        // 4. Semantic relevance filter: interactive controls + optional headings
        const is_heading = isHeadingNode(raw);
        if (!raw.interactive && !(cfg.include_non_interactive_headings && is_heading)) {
            snapshot.pruned_non_semantic += 1;
            continue;
        }

        // 5. Output node budget guard
        if (snapshot.nodes.items.len >= cfg.max_output_nodes) {
            snapshot.pruned_overflow += 1;
            continue;
        }

        // Intern normalized strings into snapshot-owned pool
        const owned_tag = internRawString(alloc, *snapshot.string_pool, raw.tag)?;
        const owned_role = internRawString(alloc, *snapshot.string_pool, raw.role)?;
        const owned_text = internNormalizedText(alloc, *snapshot.string_pool, raw.text, cfg.max_text_len)?;
        const owned_aria = internNormalizedText(alloc, *snapshot.string_pool, raw.aria_label, cfg.max_text_len)?;
        const owned_test_id = internRawString(alloc, *snapshot.string_pool, raw.test_id)?;
        const owned_href = internRawString(alloc, *snapshot.string_pool, raw.href)?;
        const owned_selector = internRawString(alloc, *snapshot.string_pool, raw.css_selector)?;
        const owned_ancestor = internRawString(alloc, *snapshot.string_pool, raw.ancestor_path)?;

        let label_view: []const u8 = "";
        if (owned_aria.len > 0) {
            label_view = owned_aria;
        } else if (owned_text.len > 0) {
            label_view = owned_text;
        } else if (owned_test_id.len > 0) {
            label_view = owned_test_id;
        } else if (owned_tag.len > 0) {
            label_view = owned_tag;
        }

        let effective_role: []const u8 = owned_role;
        if (effective_role.len == 0) {
            if (is_heading) {
                effective_role = "heading";
            } else if (owned_tag.len > 0) {
                effective_role = owned_tag;
            } else {
                effective_role = "element";
            }
        }

        let assigned_mark: u32 = 0;
        if (raw.interactive) {
            assigned_mark = next_mark_id;
            next_mark_id += 1;
        }

        snapshot.nodes.push(SemanticNode {
            mark_id: assigned_mark,
            node_id: raw.node_id,
            tag: owned_tag,
            role: effective_role,
            label: label_view,
            text: owned_text,
            aria_label: owned_aria,
            test_id: owned_test_id,
            href: owned_href,
            css_selector: owned_selector,
            ancestor_path: owned_ancestor,
            bounds: raw.bounds,
            z_index: raw.z_index,
            interactive: raw.interactive,
            disabled: raw.disabled,
            depth: raw.depth,
        }) catch return SemanticDomError.OutOfMemory;

        if (assigned_mark > 0) {
            snapshot.som_boxes.push(SomAnnotation {
                mark_id: assigned_mark,
                node_id: raw.node_id,
                center_x: raw.bounds.centerX(),
                center_y: raw.bounds.centerY(),
                bounds: raw.bounds,
                role: effective_role,
                label: label_view,
                css_selector: owned_selector,
            }) catch return SemanticDomError.OutOfMemory;
        }

        snapshot.kept_count += 1;
    }

    return snapshot;
}

fn appendEscapedLabel(buf: *OwnedBytes, label: []const u8): SemanticDomError!void {
    let i: usize = 0;
    while (i < label.len) : (i += 1) {
        const ch = label[i];
        if (ch == '"') {
            buf.appendByte('\'') catch return SemanticDomError.OutOfMemory;
        } else if (ch == '\r' || ch == '\n' || ch == '\t') {
            buf.appendByte(' ') catch return SemanticDomError.OutOfMemory;
        } else {
            buf.appendByte(ch) catch return SemanticDomError.OutOfMemory;
        }
    }
}

/// Renders a high-density LLM context projection from `snapshot`, strictly respecting `max_chars`.
/// Example line: `[1] button "Submit" @(420,310) #submit-btn`
pub fn renderCompactLlmTree(
    alloc: std.mem.Allocator,
    snapshot: &SemanticSnapshot,
    max_chars: usize,
): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    if (max_chars == 0 || snapshot.nodes.items.len == 0) {
        return out;
    }

    let line = OwnedBytes.init(alloc);
    defer line.deinit();

    let i: usize = 0;
    while (i < snapshot.nodes.items.len) : (i += 1) {
        const node = snapshot.nodes.items[i];
        line.clearRetainingCapacity();

        const role_tok: []const u8 = if (node.role.len > 0)
            node.role
        else if (node.tag.len > 0)
            node.tag
        else
            "element";

        if (node.mark_id > 0) {
            line.appendFmt("[{d}] {s}", .{ node.mark_id, role_tok }) catch return SemanticDomError.OutOfMemory;
        } else {
            line.appendFmt("[H] {s}", .{ role_tok }) catch return SemanticDomError.OutOfMemory;
        }

        if (node.label.len > 0) {
            line.appendSlice(" \"") catch return SemanticDomError.OutOfMemory;
            appendEscapedLabel(*line, node.label)?;
            line.appendByte('"') catch return SemanticDomError.OutOfMemory;
        }

        const cx = roundToI32(node.bounds.centerX());
        const cy = roundToI32(node.bounds.centerY());
        line.appendFmt(" @({d},{d})", .{ cx, cy }) catch return SemanticDomError.OutOfMemory;

        if (node.css_selector.len > 0) {
            line.appendByte(' ') catch return SemanticDomError.OutOfMemory;
            line.appendSlice(node.css_selector) catch return SemanticDomError.OutOfMemory;
        } else if (node.test_id.len > 0) {
            line.appendFmt(" [data-testid={s}]", .{ node.test_id }) catch return SemanticDomError.OutOfMemory;
        }

        if (node.disabled) {
            line.appendSlice(" [disabled]") catch return SemanticDomError.OutOfMemory;
        }

        const sep_len: usize = if (out.length() > 0) 1 else 0;
        if (out.length() + sep_len + line.length() <= max_chars) {
            if (sep_len > 0) {
                out.appendByte('\n') catch return SemanticDomError.OutOfMemory;
            }
            out.appendSlice(line.asSlice()) catch return SemanticDomError.OutOfMemory;
        } else {
            if (out.length() == 0) {
                if (max_chars >= 4) {
                    out.appendSlice(line.asSlice()[0 .. max_chars - 3]) catch return SemanticDomError.OutOfMemory;
                    out.appendSlice("...") catch return SemanticDomError.OutOfMemory;
                } else {
                    out.appendSlice(line.asSlice()[0..max_chars]) catch return SemanticDomError.OutOfMemory;
                }
            } else {
                if (out.length() + 4 <= max_chars) {
                    out.appendSlice("\n...") catch return SemanticDomError.OutOfMemory;
                } else if (out.length() + 3 <= max_chars) {
                    out.appendSlice("...") catch return SemanticDomError.OutOfMemory;
                }
            }
            break;
        }
    }

    return out;
}

// ============================================================================
// 6. Self-Healing Element Locator Engine (Multi-Signal Weighted Scoring)
// ============================================================================

struct TokenHashSet {
    hashes: [MAX_TOKEN_SET]u64 = [0; MAX_TOKEN_SET],
    len: usize = 0,

    fn insert(*_, h: u64) {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.hashes[i] == h) return;
        }
        if (_.len < MAX_TOKEN_SET) {
            _.hashes[_.len] = h;
            _.len += 1;
        }
    }

    fn contains(h: u64): bool {
        let i: usize = 0;
        while (i < _.len) : (i += 1) {
            if (_.hashes[i] == h) return true;
        }
        return false;
    }

    fn addAsciiTokens(*_, src: []const u8) {
        let pos: usize = 0;
        while (pos < src.len) {
            while (pos < src.len && !isAsciiAlnum(src[pos])) : (pos += 1) {}
            const start = pos;
            while (pos < src.len && isAsciiAlnum(src[pos])) : (pos += 1) {}
            if (pos > start) {
                let h: u64 = TOKEN_FNV_OFFSET;
                let k: usize = start;
                while (k < pos) : (k += 1) {
                    h ^= @as(u64, toLowerAscii(src[k]));
                    h *%= TOKEN_FNV_PRIME;
                }
                _.insert(h);
            }
        }
    }
}

fn tokenSetJaccard(a: TokenHashSet, b: TokenHashSet): f32 {
    if (a.len == 0 || b.len == 0) return 0.0;
    let inter: usize = 0;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (b.contains(a.hashes[i])) {
            inter += 1;
        }
    }
    const union_cnt = a.len + b.len - inter;
    if (union_cnt == 0) return 0.0;
    return @as(f32, @floatFromInt(inter)) / @as(f32, @floatFromInt(union_cnt));
}

fn singleStringJaccard(a: []const u8, b: []const u8): f32 {
    let sa = TokenHashSet {};
    sa.addAsciiTokens(a);
    let sb = TokenHashSet {};
    sb.addAsciiTokens(b);
    return tokenSetJaccard(sa, sb);
}

fn canonicalRoleClass(role_or_tag: []const u8): u8 {
    const s = trimAscii(role_or_tag);
    if (s.len == 0) return 0;
    if (eqlIgnoreCase(s, "button") || eqlIgnoreCase(s, "btn")) return 1;
    if (eqlIgnoreCase(s, "a") || eqlIgnoreCase(s, "link")) return 2;
    if (
        eqlIgnoreCase(s, "input")
        || eqlIgnoreCase(s, "textarea")
        || eqlIgnoreCase(s, "textbox")
        || eqlIgnoreCase(s, "searchbox")
    ) return 3;
    if (
        eqlIgnoreCase(s, "select")
        || eqlIgnoreCase(s, "combobox")
        || eqlIgnoreCase(s, "listbox")
    ) return 4;
    if (eqlIgnoreCase(s, "checkbox") || eqlIgnoreCase(s, "switch")) return 5;
    if (eqlIgnoreCase(s, "radio")) return 6;
    if (eqlIgnoreCase(s, "menuitem") || eqlIgnoreCase(s, "tab")) return 7;
    if (
        eqlIgnoreCase(s, "heading")
        || (s.len == 2 && toLowerAscii(s[0]) == 'h' && s[1] >= '1' && s[1] <= '6')
    ) return 8;
    return 0;
}

fn semanticRoleTagMatch(a: []const u8, b: []const u8): bool {
    const ta = trimAscii(a);
    const tb = trimAscii(b);
    if (ta.len == 0 || tb.len == 0) return false;
    if (eqlIgnoreCase(ta, tb)) return true;
    const ca = canonicalRoleClass(ta);
    const cb = canonicalRoleClass(tb);
    return ca != 0 && ca == cb;
}

fn scoreRoleTag(target: LocatorFingerprint, node: SemanticNode): f32 {
    const t_role = trimAscii(target.role);
    const t_tag = trimAscii(target.tag);
    const has_role = t_role.len > 0;
    const has_tag = t_tag.len > 0;
    if (!has_role && !has_tag) return 0.0;

    let role_hit = false;
    if (has_role) {
        role_hit = semanticRoleTagMatch(t_role, node.role) || semanticRoleTagMatch(t_role, node.tag);
    }

    let tag_hit = false;
    if (has_tag) {
        tag_hit = semanticRoleTagMatch(t_tag, node.tag) || semanticRoleTagMatch(t_tag, node.role);
    }

    if (has_role && has_tag) {
        let s: f32 = 0.0;
        if (role_hit) s += 0.70;
        if (tag_hit) s += 0.30;
        return s;
    }
    if (has_role) return if (role_hit) 1.0 else 0.0;
    return if (tag_hit) 1.0 else 0.0;
}

fn scoreTextLabel(target: LocatorFingerprint, node: SemanticNode): f32 {
    const t_aria = trimAscii(target.aria_label);
    const t_text = trimAscii(target.text);
    if (t_aria.len == 0 && t_text.len == 0) return 0.0;

    if (t_aria.len > 0) {
        if (eqlIgnoreCase(t_aria, node.aria_label) || eqlIgnoreCase(t_aria, node.label)) {
            return 1.0;
        }
    }
    if (t_text.len > 0) {
        if (eqlIgnoreCase(t_text, node.text) || eqlIgnoreCase(t_text, node.label)) {
            return 1.0;
        }
    }

    let combined_t = TokenHashSet {};
    combined_t.addAsciiTokens(t_aria);
    combined_t.addAsciiTokens(t_text);

    let combined_n = TokenHashSet {};
    combined_n.addAsciiTokens(node.aria_label);
    combined_n.addAsciiTokens(node.text);
    combined_n.addAsciiTokens(node.label);

    let best = tokenSetJaccard(combined_t, combined_n);

    if (t_aria.len > 0 && node.aria_label.len > 0) {
        const j_aria = singleStringJaccard(t_aria, node.aria_label);
        if (j_aria > best) best = j_aria;
    }
    if (t_text.len > 0 && node.text.len > 0) {
        const j_text = singleStringJaccard(t_text, node.text);
        if (j_text > best) best = j_text;
    }
    return best;
}

fn scoreSpatialProximity(prev: DomRect, curr: DomRect, viewport: DomRect): f32 {
    if (prev.area() <= 0.0 || curr.area() <= 0.0) return 0.0;
    const vp_w: f32 = if (viewport.width > 0.0) viewport.width else 1280.0;
    const vp_h: f32 = if (viewport.height > 0.0) viewport.height else 800.0;
    const diag: f32 = std.math.sqrt(vp_w * vp_w + vp_h * vp_h);
    const max_dist: f32 = diag * 0.35;
    if (max_dist <= 0.0) return 0.0;

    const dist = prev.centerDistance(curr);
    let dist_score: f32 = 1.0 - (dist / max_dist);
    if (dist_score < 0.0) dist_score = 0.0;

    const iou_score = prev.iou(curr);
    return if (iou_score > dist_score) iou_score else dist_score;
}

struct HealScoreDetail {
    confidence_bps: u16 = 0,
    matched_signals: u8 = 0,
    exact_kind: u8 = 0, // 0 = weighted, 1 = exact test_id, 2 = exact css_selector
}

fn evaluateCandidate(
    target: LocatorFingerprint,
    node: SemanticNode,
    viewport: DomRect,
): HealScoreDetail {
    const t_tid = trimAscii(target.test_id);
    const t_sel = trimAscii(target.css_selector);
    const t_role = trimAscii(target.role);
    const t_tag = trimAscii(target.tag);
    const t_text = trimAscii(target.text);
    const t_aria = trimAscii(target.aria_label);
    const t_path = trimAscii(target.ancestor_path);
    const has_prev_bounds = target.prev_bounds.area() > 0.0;

    let signals: u8 = 0;

    const s_role = scoreRoleTag(target, node);
    if (s_role >= 0.5) signals |= SIGNAL_ROLE_TAG;

    const s_text = scoreTextLabel(target, node);
    if (s_text > 0.0) signals |= SIGNAL_TEXT_LABEL;

    const s_path = if (t_path.len > 0 && node.ancestor_path.len > 0)
        singleStringJaccard(t_path, node.ancestor_path)
    else
        0.0;
    if (s_path > 0.0) signals |= SIGNAL_ANCESTOR_PATH;

    const s_spatial = if (has_prev_bounds)
        scoreSpatialProximity(target.prev_bounds, node.bounds, viewport)
    else
        0.0;
    if (s_spatial >= 0.25) signals |= SIGNAL_SPATIAL_PROXIMITY;

    // Priority 1: Exact `test_id` match
    if (t_tid.len > 0 && node.test_id.len > 0 && std.mem.eql(u8, t_tid, node.test_id)) {
        signals |= SIGNAL_TEST_ID;
        if (t_sel.len > 0 && node.css_selector.len > 0 && std.mem.eql(u8, t_sel, node.css_selector)) {
            signals |= SIGNAL_CSS_SELECTOR;
        }
        return HealScoreDetail {
            confidence_bps: MAX_HEAL_CONFIDENCE_BPS,
            matched_signals: signals,
            exact_kind: 1,
        };
    }

    // Priority 2: Exact `css_selector` match (unless `test_id` actively conflicts)
    const test_id_conflict = t_tid.len > 0 && node.test_id.len > 0 && !std.mem.eql(u8, t_tid, node.test_id);
    if (!test_id_conflict && t_sel.len > 0 && node.css_selector.len > 0 && std.mem.eql(u8, t_sel, node.css_selector)) {
        signals |= SIGNAL_CSS_SELECTOR;
        return HealScoreDetail {
            confidence_bps: 9800,
            matched_signals: signals,
            exact_kind: 2,
        };
    }

    // Priority 3: Multi-signal weighted healing
    // Weights: test_id 40% (4000) + role/tag 20% (2000) + aria_label/text 25% (2500) + ancestor_path & spatial 15% (1500)
    let avail_weight: f32 = 0.0;
    let earned: f32 = 0.0;

    if (t_tid.len > 0) {
        avail_weight += 4000.0;
        const s_tid = if (node.test_id.len > 0) singleStringJaccard(t_tid, node.test_id) else 0.0;
        if (s_tid > 0.0) {
            signals |= SIGNAL_TEST_ID;
            earned += 4000.0 * s_tid;
        }
    }

    if (t_role.len > 0 || t_tag.len > 0) {
        avail_weight += 2000.0;
        earned += 2000.0 * s_role;
    }

    if (t_aria.len > 0 || t_text.len > 0) {
        avail_weight += 2500.0;
        earned += 2500.0 * s_text;
    }

    if (t_path.len > 0 || has_prev_bounds) {
        avail_weight += 1500.0;
        if (t_path.len > 0 && has_prev_bounds) {
            earned += 800.0 * s_path + 700.0 * s_spatial;
        } else if (t_path.len > 0) {
            earned += 1500.0 * s_path;
        } else {
            earned += 1500.0 * s_spatial;
        }
    }

    if (avail_weight <= 0.0) {
        return HealScoreDetail {};
    }

    const norm_bps_f: f32 = (earned / avail_weight) * 10000.0;
    let bps_i: i32 = roundToI32(norm_bps_f);
    if (bps_i < 0) bps_i = 0;
    if (bps_i > 10000) bps_i = 10000;

    return HealScoreDetail {
        confidence_bps: @intCast(bps_i),
        matched_signals: signals,
        exact_kind: 0,
    };
}

fn appendSignalName(buf: *OwnedBytes, first: *bool, name: []const u8): SemanticDomError!void {
    if (!first.*) {
        buf.appendByte('+') catch return SemanticDomError.OutOfMemory;
    }
    buf.appendSlice(name) catch return SemanticDomError.OutOfMemory;
    first.* = false;
}

fn formatHealReason(
    alloc: std.mem.Allocator,
    detail: HealScoreDetail,
): SemanticDomError!OwnedBytes {
    let reason = OwnedBytes.init(alloc);
    errdefer reason.deinit();

    if (detail.exact_kind == 1) {
        reason.appendFmt("exact test_id match ({d}bps)", .{ detail.confidence_bps }) catch return SemanticDomError.OutOfMemory;
        return reason;
    }
    if (detail.exact_kind == 2) {
        reason.appendFmt("exact css_selector match ({d}bps)", .{ detail.confidence_bps }) catch return SemanticDomError.OutOfMemory;
        return reason;
    }

    reason.appendSlice("healed via ") catch return SemanticDomError.OutOfMemory;
    let first = true;
    if ((detail.matched_signals & SIGNAL_TEST_ID) != 0) appendSignalName(*reason, *first, "test_id")?;
    if ((detail.matched_signals & SIGNAL_ROLE_TAG) != 0) appendSignalName(*reason, *first, "role/tag")?;
    if ((detail.matched_signals & SIGNAL_TEXT_LABEL) != 0) appendSignalName(*reason, *first, "text/aria")?;
    if ((detail.matched_signals & SIGNAL_ANCESTOR_PATH) != 0) appendSignalName(*reason, *first, "ancestor_path")?;
    if ((detail.matched_signals & SIGNAL_SPATIAL_PROXIMITY) != 0) appendSignalName(*reason, *first, "spatial")?;
    if (first) {
        reason.appendSlice("none") catch return SemanticDomError.OutOfMemory;
    }
    reason.appendFmt(" ({d}bps)", .{ detail.confidence_bps }) catch return SemanticDomError.OutOfMemory;
    return reason;
}

/// Self-healing element locator.
/// Prioritizes exact `test_id` / `css_selector` match, falling back to multi-signal
/// weighted scoring across `test_id` (40%), `role/tag` (20%), `aria_label/text` ASCII
/// token Jaccard (25%), and `ancestor_path` + spatial proximity (15%).
/// Returns `null` when no candidate meets `min_confidence_bps`.
pub fn healElementLocator(
    alloc: std.mem.Allocator,
    target: LocatorFingerprint,
    snapshot: &SemanticSnapshot,
    min_confidence_bps: u16,
): HealedCandidate?! {
    if (snapshot.nodes.items.len == 0) return null;

    let best_idx: usize = 0;
    let has_best = false;
    let best_detail = HealScoreDetail {};

    let i: usize = 0;
    while (i < snapshot.nodes.items.len) : (i += 1) {
        const node = snapshot.nodes.items[i];
        const detail = evaluateCandidate(target, node, snapshot.viewport);
        if (detail.confidence_bps == 0) continue;

        let is_better = false;
        if (!has_best) {
            is_better = true;
        } else if (detail.confidence_bps != best_detail.confidence_bps) {
            is_better = detail.confidence_bps > best_detail.confidence_bps;
        } else {
            const c_cnt: u8 = @popCount(detail.matched_signals);
            const b_cnt: u8 = @popCount(best_detail.matched_signals);
            if (c_cnt != b_cnt) {
                is_better = c_cnt > b_cnt;
            } else {
                const best_node = snapshot.nodes.items[best_idx];
                if (node.mark_id > 0 && best_node.mark_id == 0) {
                    is_better = true;
                }
            }
        }

        if (is_better) {
            has_best = true;
            best_idx = i;
            best_detail = detail;
        }
    }

    if (!has_best || best_detail.confidence_bps < min_confidence_bps) {
        return null;
    }

    const winner = snapshot.nodes.items[best_idx];
    let sel_owned = OwnedBytes.fromSlice(alloc, winner.css_selector) catch return SemanticDomError.OutOfMemory;
    errdefer sel_owned.deinit();

    let reason_owned = formatHealReason(alloc, best_detail)?;
    errdefer reason_owned.deinit();

    return HealedCandidate {
        mark_id: winner.mark_id,
        node_id: winner.node_id,
        confidence_bps: best_detail.confidence_bps,
        matched_signals: best_detail.matched_signals,
        css_selector: sel_owned,
        reason: reason_owned,
        active: true,
    };
}
