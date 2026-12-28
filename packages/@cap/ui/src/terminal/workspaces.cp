// Origin: Ported from _ref/blood/pkg/ui/terminal/workspaces.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Multi-pane binary split tree (horizontal/vertical splits, zoom pane, geometric focus direction
// navigation, ratio adjustment) + pure multi-tab workspace persistence & LRU idle detach manager.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";
import { FACE_MONO, isFiniteF32 } from "../gpu/abi.cp";
import { TermTheme, ThemeKind } from "./theme.cp";
import { CellMetrics, GridSize, HostPlatform, OptionAsAlt } from "./input.cp";
import { BidiDirection } from "./sessionState.cp";
import { encodeModeRestoreVt, formatTerminalVt } from "./sessionParser.cp";
import {
    DEFAULT_FONT_SIZE_PT, DEFAULT_SCROLLBACK_LINES, PaneAction, PaneActionList, PaneState,
    defaultOptionAsAlt,
} from "./sessionCore.cp";

// ============================================================================
// Multi-Pane Binary Split Tree, Focus Direction Navigation & Zoom Pane
// ============================================================================

pub enum SplitAxis: u8 {
    Horizontal = 0, // Left | Right
    Vertical = 1,   // Top / Bottom
}

pub enum SplitDirection: u8 {
    Left = 0,
    Right = 1,
    Up = 2,
    Down = 3,
}

pub enum SplitNodeKind: u8 {
    Free = 0,
    Leaf = 1,
    Branch = 2,
}

pub const NO_SPLIT_NODE: u32 = 0xFFFF_FFFF;

/// Computed layout rectangle for one visible terminal pane leaf.
pub struct PaneRect {
    pane_id: u64 = 0,
    x: f32 = 0.0,
    y: f32 = 0.0,
    w: f32 = 0.0,
    h: f32 = 0.0,

    fn centerX(): f32 { return _.x + _.w * 0.5; }
    fn centerY(): f32 { return _.y + _.h * 0.5; }
    fn right(): f32 { return _.x + _.w; }
    fn bottom(): f32 { return _.y + _.h; }

    fn contains(px: f32, py: f32): bool {
        return px >= _.x && px < _.right() && py >= _.y && py < _.bottom();
    }
}

pub struct SplitNode {
    kind: SplitNodeKind = SplitNodeKind.Free,
    parent: u32 = NO_SPLIT_NODE,
    axis: SplitAxis = SplitAxis.Horizontal,
    ratio: f32 = 0.5,
    first: u32 = NO_SPLIT_NODE,
    second: u32 = NO_SPLIT_NODE,
    pane_id: u64 = 0,
}

fn clampRatio(r: f32): f32 {
    if (!isFiniteF32(r)) return 0.5;
    if (r < 0.1) return 0.1;
    if (r > 0.9) return 0.9;
    return r;
}

/// Arena-backed binary split tree supporting arbitrary nested splits, zoom pane,
/// ratio resizing, pane closure with sibling promotion, and geometric focus navigation.
pub struct SplitTree {
    nodes: ManagedVec<SplitNode>,
    root: u32 = NO_SPLIT_NODE,
    focused_pane: u64 = 0,
    zoomed_pane: u64? = null,

    static fn init(alloc: std.mem.Allocator, root_pane_id: u64): SplitTree ! RaiiColError {
        let tree = SplitTree{
            nodes: ManagedVec<SplitNode>.init(alloc),
            root: 0,
            focused_pane: root_pane_id,
            zoomed_pane: null,
        };
        tree.nodes.push(SplitNode{
            kind: SplitNodeKind.Leaf,
            parent: NO_SPLIT_NODE,
            pane_id: root_pane_id,
        })?;
        return tree;
    }

    ~init() {
        _.nodes.~init();
    }

    fn focusedPane(): u64 { return _.focused_pane; }
    fn isZoomed(): bool { return _.zoomed_pane != null; }
    fn zoomedPane(): u64? { return _.zoomed_pane; }

    fn findLeafIndex(pane_id: u64): u32? {
        const sl = _.nodes.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].kind == SplitNodeKind.Leaf && sl[i].pane_id == pane_id) {
                return i as u32;
            }
        }
        return null;
    }

    fn paneCount(): usize {
        const sl = _.nodes.asSlice();
        let count: usize = 0;
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].kind == SplitNodeKind.Leaf) count += 1;
        }
        return count;
    }

    fn leafIds(out: *ManagedVec<u64>): void ! RaiiColError {
        out.clearRetainingCapacity();
        const sl = _.nodes.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].kind == SplitNodeKind.Leaf) out.push(sl[i].pane_id)?;
        }
    }

    fn allocNode(*_, node: SplitNode): u32 ! RaiiColError {
        let mut_sl = _.nodes.asMutSlice();
        let i: usize = 0;
        while (i < mut_sl.len) : (i += 1) {
            if (mut_sl[i].kind == SplitNodeKind.Free) {
                mut_sl[i] = node;
                return i as u32;
            }
        }
        const idx: u32 = _.nodes.length() as u32;
        _.nodes.push(node)?;
        return idx;
    }

    /// Splits leaf `target_pane_id` along `axis` (`Horizontal` = left|right, `Vertical` = top/bottom),
    /// placing `new_pane_id` in the second child and focusing `new_pane_id`.
    fn split(*_, target_pane_id: u64, new_pane_id: u64, axis: SplitAxis, ratio: f32): bool ! RaiiColError {
        if (_.findLeafIndex(new_pane_id) != null) return false;
        const leaf_idx = _.findLeafIndex(target_pane_id) ?? return false;
        const old_parent = _.nodes.asSlice()[leaf_idx as usize].parent;

        const first_idx = _.allocNode(SplitNode{
            kind: SplitNodeKind.Leaf,
            parent: leaf_idx,
            pane_id: target_pane_id,
        })?;
        const second_idx = _.allocNode(SplitNode{
            kind: SplitNodeKind.Leaf,
            parent: leaf_idx,
            pane_id: new_pane_id,
        })?;
        _.nodes.asMutSlice()[leaf_idx as usize] = SplitNode{
            kind: SplitNodeKind.Branch,
            parent: old_parent,
            axis: axis,
            ratio: clampRatio(ratio),
            first: first_idx,
            second: second_idx,
            pane_id: 0,
        };
        _.zoomed_pane = null;
        _.focused_pane = new_pane_id;
        return true;
    }

    /// Closes leaf `pane_id`, promoting its sibling into its parent slot. Cannot close the last leaf.
    fn closePane(*_, pane_id: u64): bool {
        if (_.paneCount() <= 1) return false;
        const leaf_idx = _.findLeafIndex(pane_id) ?? return false;
        const parent_idx = _.nodes.asSlice()[leaf_idx as usize].parent;
        if (parent_idx == NO_SPLIT_NODE) return false;

        let mut_sl = _.nodes.asMutSlice();
        const parent = mut_sl[parent_idx as usize];
        const sibling_idx = if (parent.first == leaf_idx) parent.second else parent.first;
        const grandparent_idx = parent.parent;

        mut_sl[sibling_idx as usize].parent = grandparent_idx;
        if (grandparent_idx == NO_SPLIT_NODE) {
            _.root = sibling_idx;
        } else {
            if (mut_sl[grandparent_idx as usize].first == parent_idx) {
                mut_sl[grandparent_idx as usize].first = sibling_idx;
            } else {
                mut_sl[grandparent_idx as usize].second = sibling_idx;
            }
        }
        mut_sl[leaf_idx as usize] = SplitNode{};
        mut_sl[parent_idx as usize] = SplitNode{};

        if (zp := _.zoomed_pane) {
            if (zp == pane_id) _.zoomed_pane = null;
        }
        if (_.focused_pane == pane_id) {
            _.focused_pane = _.firstLeafUnder(sibling_idx);
        }
        return true;
    }

    fn firstLeafUnder(node_idx: u32): u64 {
        const sl = _.nodes.asSlice();
        let cur = node_idx;
        let guard: usize = 0;
        while (cur != NO_SPLIT_NODE && (cur as usize) < sl.len && guard < 256) : (guard += 1) {
            const n = sl[cur as usize];
            if (n.kind == SplitNodeKind.Leaf) return n.pane_id;
            if (n.kind != SplitNodeKind.Branch) break;
            cur = n.first;
        }
        return 0;
    }

    /// Adjusts the split ratio of the nearest ancestor branch owning `pane_id`.
    fn adjustRatio(*_, pane_id: u64, delta: f32): bool {
        const leaf_idx = _.findLeafIndex(pane_id) ?? return false;
        const parent_idx = _.nodes.asSlice()[leaf_idx as usize].parent;
        if (parent_idx == NO_SPLIT_NODE) return false;
        let mut_sl = _.nodes.asMutSlice();
        mut_sl[parent_idx as usize].ratio = clampRatio(mut_sl[parent_idx as usize].ratio + delta);
        return true;
    }

    fn focusPane(*_, pane_id: u64): bool {
        if (_.findLeafIndex(pane_id) == null) return false;
        _.focused_pane = pane_id;
        return true;
    }

    fn toggleZoom(*_): bool {
        if (_.zoomed_pane != null) {
            _.zoomed_pane = null;
            return false;
        }
        if (_.paneCount() <= 1) return false;
        _.zoomed_pane = _.focused_pane;
        return true;
    }

    fn layoutNode(node_idx: u32, x: f32, y: f32, w: f32, h: f32, gap: f32, out: *ManagedVec<PaneRect>): void ! RaiiColError {
        if (node_idx == NO_SPLIT_NODE) return;
        const sl = _.nodes.asSlice();
        if ((node_idx as usize) >= sl.len) return;
        const n = sl[node_idx as usize];
        if (n.kind == SplitNodeKind.Leaf) {
            out.push(PaneRect{ pane_id: n.pane_id, x: x, y: y, w: w, h: h })?;
            return;
        }
        if (n.kind != SplitNodeKind.Branch) return;
        const g: f32 = if (gap > 0.0) gap else 0.0;
        if (n.axis == SplitAxis.Horizontal) {
            const avail = if (w > g) (w - g) else 0.0;
            const w1 = avail * n.ratio;
            const w2 = avail - w1;
            _.layoutNode(n.first, x, y, w1, h, gap, out)?;
            _.layoutNode(n.second, x + w1 + g, y, w2, h, gap, out)?;
        } else {
            const avail = if (h > g) (h - g) else 0.0;
            const h1 = avail * n.ratio;
            const h2 = avail - h1;
            _.layoutNode(n.first, x, y, w, h1, gap, out)?;
            _.layoutNode(n.second, x, y + h1 + g, w, h2, gap, out)?;
        }
    }

    /// Computes exact `PaneRect`s for every visible leaf pane (single full rect when zoomed).
    fn layout(x: f32, y: f32, w: f32, h: f32, gap: f32, out: *ManagedVec<PaneRect>): void ! RaiiColError {
        out.clearRetainingCapacity();
        if (zp := _.zoomed_pane) {
            if (_.findLeafIndex(zp) != null) {
                out.push(PaneRect{ pane_id: zp, x: x, y: y, w: w, h: h })?;
                return;
            }
        }
        _.layoutNode(_.root, x, y, w, h, gap, out)?;
    }

    /// Geometric focus navigation moving focus to the nearest neighbor pane in `dir`.
    fn focusDirection(*_, alloc: std.mem.Allocator, dir: SplitDirection, x: f32, y: f32, w: f32, h: f32, gap: f32): u64? ! RaiiColError {
        if (_.zoomed_pane != null) return null;
        let rects = ManagedVec<PaneRect>.init(alloc);
        _.layout(x, y, w, h, gap, *rects)?;
        const sl = rects.asSlice();
        let cur_rect: PaneRect? = null;
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].pane_id == _.focused_pane) { cur_rect = sl[i]; break; }
        }
        const cur = cur_rect ?? return null;

        let best_id: u64? = null;
        let best_score: f32 = 1.0e30;
        let j: usize = 0;
        while (j < sl.len) : (j += 1) {
            const cand = sl[j];
            if (cand.pane_id == cur.pane_id) continue;
            const dx = cand.centerX() - cur.centerX();
            const dy = cand.centerY() - cur.centerY();
            let valid = false;
            let primary: f32 = 0.0;
            let perp: f32 = 0.0;
            switch (dir) {
                .Left => { valid = cand.right() <= cur.x + 1.0 || dx < -1.0; primary = -dx; perp = if (dy >= 0.0) dy else -dy; },
                .Right => { valid = cand.x >= cur.right() - 1.0 || dx > 1.0; primary = dx; perp = if (dy >= 0.0) dy else -dy; },
                .Up => { valid = cand.bottom() <= cur.y + 1.0 || dy < -1.0; primary = -dy; perp = if (dx >= 0.0) dx else -dx; },
                .Down => { valid = cand.y >= cur.bottom() - 1.0 || dy > 1.0; primary = dy; perp = if (dx >= 0.0) dx else -dx; },
            }
            if (valid && primary > 0.0) {
                const score = primary + perp * 2.0;
                if (score < best_score) {
                    best_score = score;
                    best_id = cand.pane_id;
                }
            }
        }
        if (nid := best_id) {
            _.focused_pane = nid;
            return nid;
        }
        return null;
    }
}

// ============================================================================
// Multi-Tab Workspace Persistence & LRU Idle Detach Manager (`workspaces.blood`)
// ============================================================================

/// Pane display and input configuration preserved across detach/reattach snapshots.
pub struct PaneProfile {
    platform: HostPlatform = HostPlatform.Other,
    metrics: CellMetrics = CellMetrics{},
    font_size_pt: f32 = DEFAULT_FONT_SIZE_PT,
    mono_face: u8 = FACE_MONO,
    bold_face: u8 = FACE_MONO,
    italic_face: u8 = FACE_MONO,
    bold_italic_face: u8 = FACE_MONO,
    option_as_alt: OptionAsAlt = OptionAsAlt.Both,
    min_contrast: f32 = 1.0,
    color_emoji_icons: bool = false,
    scrollback_lines: usize = DEFAULT_SCROLLBACK_LINES,
    bg_alpha: f32 = 1.0,
    dim_alpha: f32 = 0.0,
    cursor_blink_enabled: bool = true,
    copy_on_select: bool = false,
    bidi_enabled: bool = false,
    bidi_direction: BidiDirection = BidiDirection.Ltr,

    static fn defaultProfile(): PaneProfile {
        const plat = HostPlatform.current();
        return PaneProfile{ platform: plat, option_as_alt: defaultOptionAsAlt(plat) };
    }

    static fn fromPane(pane: *PaneState): PaneProfile {
        return PaneProfile{
            platform: pane.platform,
            metrics: pane.metrics,
            font_size_pt: pane.font_size_pt,
            mono_face: pane.mono_face,
            bold_face: pane.bold_face,
            italic_face: pane.italic_face,
            bold_italic_face: pane.bold_italic_face,
            option_as_alt: pane.option_as_alt,
            min_contrast: pane.min_contrast,
            color_emoji_icons: pane.color_emoji_icons,
            scrollback_lines: pane.scrollback_lines,
            bg_alpha: pane.bg_alpha,
            dim_alpha: pane.dim_alpha,
            cursor_blink_enabled: pane.cursor_blink_enabled,
            copy_on_select: pane.copy_on_select,
            bidi_enabled: pane.bidi_enabled,
            bidi_direction: pane.bidi_direction,
        };
    }
}

pub struct TabAction {
    tab_id: OwnedBytes,
    action: PaneAction,

    ~init() {
        _.tab_id.~init();
        _.action.~init();
    }
}

pub struct TabActionList {
    items: ManagedVec<TabAction>,

    static fn init(alloc: std.mem.Allocator): TabActionList {
        return TabActionList{ items: ManagedVec<TabAction>.init(alloc) };
    }

    fn length(): usize { return _.items.length(); }
    fn asSlice(): []const TabAction { return _.items.asSlice(); }
    fn push(*_, move item: TabAction): void ! RaiiColError { _.items.push(move item)?; }

    fn clear(*_) {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.items.clearRetainingCapacity();
    }

    ~init() {
        let sl = _.items.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.items.~init();
    }
}

/// Serialized snapshot of a detached terminal tab (zero live VT grid allocation).
pub struct DetachedTab {
    vt_snapshot: OwnedBytes,
    mode_restore_vt: OwnedBytes,
    size: GridSize = GridSize{},
    title: OwnedBytes,
    cwd: OwnedBytes,
    cursor: u64? = null,
    detached_at_ns: u64 = 0,
    theme_kind: ThemeKind = ThemeKind.Dark,
    profile: PaneProfile = PaneProfile{},
    custom_theme: TermTheme? = null,

    static fn empty(alloc: std.mem.Allocator): DetachedTab {
        return DetachedTab{
            vt_snapshot: OwnedBytes.init(alloc),
            mode_restore_vt: OwnedBytes.init(alloc),
            size: GridSize.init(1, 1),
            title: OwnedBytes.init(alloc),
            cwd: OwnedBytes.init(alloc),
        };
    }

    fn clone(alloc: std.mem.Allocator, cursor_override: u64?): DetachedTab ! RaiiColError {
        return DetachedTab{
            vt_snapshot: OwnedBytes.fromSlice(alloc, _.vt_snapshot.asSlice())?,
            mode_restore_vt: OwnedBytes.fromSlice(alloc, _.mode_restore_vt.asSlice())?,
            size: _.size,
            title: OwnedBytes.fromSlice(alloc, _.title.asSlice())?,
            cwd: OwnedBytes.fromSlice(alloc, _.cwd.asSlice())?,
            cursor: cursor_override,
            detached_at_ns: _.detached_at_ns,
            theme_kind: _.theme_kind,
            profile: _.profile,
            custom_theme: _.custom_theme,
        };
    }

    ~init() {
        _.vt_snapshot.~init();
        _.mode_restore_vt.~init();
        _.title.~init();
        _.cwd.~init();
    }
}

pub struct WorkspaceConfig {
    max_warm_background: u64 = 4,
    detach_after_ns: u64 = 90_000_000_000,
    max_persist_rows: usize = 2000,
    persist_debounce_ns: u64 = 1_000_000_000,
}

pub struct WorkspaceTickReport {
    detached_count: u64 = 0,
    compressed_pages: u64 = 0,
    persist_ready_count: u64 = 0,
}

struct WorkspaceEntry {
    id: OwnedBytes,
    is_live: bool = true,
    live_pane: PaneState? = null,
    detached: DetachedTab? = null,
    last_focused_ns: u64 = 0,
    focus_seq: u64 = 0,
    dirty_since_ns: u64? = null,
    cursor: u64? = null,

    ~init() {
        _.id.~init();
        if (_.live_pane != null) {
            let p = move _.live_pane.?;
            p.~init();
            _.live_pane = null;
        }
        if (_.detached != null) {
            let d = move _.detached.?;
            d.~init();
            _.detached = null;
        }
    }
}

fn snapshotPane(alloc: std.mem.Allocator, pane: *PaneState, cursor: u64?, max_rows: usize, now_ns: u64): DetachedTab ! RaiiColError {
    const kind = pane.theme_kind;
    const custom: TermTheme? = if (!pane.theme.eql(TermTheme.forKind(kind))) pane.theme else null;
    return DetachedTab{
        vt_snapshot: formatTerminalVt(alloc, pane.term, max_rows)?,
        mode_restore_vt: encodeModeRestoreVt(alloc, pane.term)?,
        size: pane.term.size(),
        title: OwnedBytes.fromSlice(alloc, pane.term.title())?,
        cwd: OwnedBytes.fromSlice(alloc, pane.term.cwd())?,
        cursor: cursor,
        detached_at_ns: now_ns,
        theme_kind: kind,
        profile: PaneProfile.fromPane(pane),
        custom_theme: custom,
    };
}

fn reattachTab(alloc: std.mem.Allocator, tab: *DetachedTab, now_ns: u64): PaneState ! RaiiColError {
    let pane = PaneState.withScrollback(alloc, tab.size.rows, tab.size.cols, tab.theme_kind, tab.profile.scrollback_lines, tab.profile.platform)?;
    pane.setMetrics(tab.profile.metrics, tab.profile.font_size_pt);
    pane.mono_face = tab.profile.mono_face;
    pane.bold_face = tab.profile.bold_face;
    pane.italic_face = tab.profile.italic_face;
    pane.bold_italic_face = tab.profile.bold_italic_face;
    pane.option_as_alt = tab.profile.option_as_alt;
    pane.min_contrast = tab.profile.min_contrast;
    pane.color_emoji_icons = tab.profile.color_emoji_icons;
    pane.bg_alpha = tab.profile.bg_alpha;
    pane.dim_alpha = tab.profile.dim_alpha;
    pane.cursor_blink_enabled = tab.profile.cursor_blink_enabled;
    pane.copy_on_select = tab.profile.copy_on_select;
    pane.bidi_enabled = tab.profile.bidi_enabled;
    pane.bidi_direction = tab.profile.bidi_direction;
    let scratch = PaneActionList.init(alloc);
    if (custom := tab.custom_theme) {
        pane.setCustomTheme(custom, tab.theme_kind, *scratch)?;
        scratch.clear();
    }
    if (!tab.vt_snapshot.isEmpty()) {
        pane.feed(tab.vt_snapshot.asSlice(), now_ns, *scratch)?;
    }
    if (!tab.mode_restore_vt.isEmpty()) {
        scratch.clear();
        pane.feed(tab.mode_restore_vt.asSlice(), now_ns, *scratch)?;
    }
    pane.restoreMetadata(tab.title.asSlice(), tab.cwd.asSlice())?;
    pane.last_activity_ns = now_ns;
    return pane;
}

fn paneIsDetachable(pane: *PaneState): bool {
    return !pane.term.isAltScreen() && pane.parser.isGround() && pane.term.primary.kitty_depth <= 1;
}

fn elapsedReached(now_ns: u64, since_ns: u64, threshold_ns: u64): bool {
    return now_ns >= since_ns && (now_ns - since_ns) >= threshold_ns;
}

/// Manages a collection of terminal tabs across live and LRU-detached states.
pub struct WorkspaceManager {
    alloc: std.mem.Allocator,
    entries: ManagedVec<WorkspaceEntry>,
    active_id: OwnedBytes,
    has_active: bool = false,
    config: WorkspaceConfig = WorkspaceConfig{},
    next_seq: u64 = 1,

    static fn init(alloc: std.mem.Allocator): WorkspaceManager {
        return WorkspaceManager.withConfig(alloc, WorkspaceConfig{});
    }

    static fn withConfig(alloc: std.mem.Allocator, cfg: WorkspaceConfig): WorkspaceManager {
        return WorkspaceManager{
            alloc: alloc,
            entries: ManagedVec<WorkspaceEntry>.init(alloc),
            active_id: OwnedBytes.init(alloc),
            config: cfg,
        };
    }

    ~init() {
        let sl = _.entries.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { sl[i].~init(); }
        _.entries.~init();
        _.active_id.~init();
    }

    fn getConfig(): WorkspaceConfig { return _.config; }
    fn tabCount(): usize { return _.entries.length(); }

    fn activeId(): ([]const u8)? {
        if (!_.has_active) return null;
        return _.active_id.asSlice();
    }

    fn isActiveId(id: []const u8): bool {
        return _.has_active && std.mem.eql(u8, _.active_id.asSlice(), id);
    }

    fn indexOf(id: []const u8): usize? {
        const sl = _.entries.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (std.mem.eql(u8, sl[i].id.asSlice(), id)) return i;
        }
        return null;
    }

    fn isLive(id: []const u8): bool {
        if (idx := _.indexOf(id)) return _.entries.asSlice()[idx].is_live;
        return false;
    }

    fn liveCount(): usize {
        const sl = _.entries.asSlice();
        let c: usize = 0;
        let i: usize = 0;
        while (i < sl.len) : (i += 1) { if (sl[i].is_live) c += 1; }
        return c;
    }

    fn detachedCount(): usize {
        return _.entries.length() - _.liveCount();
    }

    /// Registers a new live tab under `id`. Returns `false` if `id` already exists.
    fn open(*_, id: []const u8, move pane: PaneState, now_ns: u64): bool ! RaiiColError {
        if (_.indexOf(id) != null) {
            return false;
        }
        const seq = _.next_seq;
        _.next_seq +%= 1;
        _.entries.push(WorkspaceEntry{
            id: OwnedBytes.fromSlice(_.alloc, id)?,
            is_live: true,
            live_pane: move pane,
            detached: null,
            last_focused_ns: now_ns,
            focus_seq: seq,
        })?;
        if (!_.has_active) {
            _.active_id.clearRetainingCapacity();
            _.active_id.appendSlice(id)?;
            _.has_active = true;
        }
        return true;
    }

    /// Registers a previously persisted `DetachedTab` under `id` without allocating a live `PaneState`.
    fn restoreDetached(*_, id: []const u8, move tab: DetachedTab): bool ! RaiiColError {
        if (_.indexOf(id) != null) {
            return false;
        }
        const seq = _.next_seq;
        _.next_seq +%= 1;
        const det_at = tab.detached_at_ns;
        const cur = tab.cursor;
        _.entries.push(WorkspaceEntry{
            id: OwnedBytes.fromSlice(_.alloc, id)?,
            is_live: false,
            live_pane: null,
            detached: move tab,
            last_focused_ns: det_at,
            focus_seq: seq,
            cursor: cur,
        })?;
        return true;
    }

    /// Focuses tab `id`, transparently reattaching it into a live `PaneState` when detached.
    fn focus(*_, id: []const u8, now_ns: u64): bool ! RaiiColError {
        const idx = _.indexOf(id) ?? return false;
        if (_.has_active && !std.mem.eql(u8, _.active_id.asSlice(), id)) {
            if (prev_idx := _.indexOf(_.active_id.asSlice())) {
                const prev_seq = _.next_seq;
                _.next_seq +%= 1;
                _.entries.asMutSlice()[prev_idx].last_focused_ns = now_ns;
                _.entries.asMutSlice()[prev_idx].focus_seq = prev_seq;
            }
        }
        const seq = _.next_seq;
        _.next_seq +%= 1;
        let sl = _.entries.asMutSlice();
        sl[idx].last_focused_ns = now_ns;
        sl[idx].focus_seq = seq;
        if (!sl[idx].is_live && sl[idx].detached != null) {
            let det = move sl[idx].detached.?;
            sl[idx].detached = null;
            let live = reattachTab(_.alloc, *det, now_ns)?;
            det.~init();
            sl[idx].live_pane = move live;
            sl[idx].is_live = true;
        }
        _.active_id.clearRetainingCapacity();
        _.active_id.appendSlice(id)?;
        _.has_active = true;
        return true;
    }

    /// Removes tab `id`, releasing its live or detached state.
    fn close(*_, id: []const u8): bool {
        const idx = _.indexOf(id) ?? return false;
        const was_active = _.isActiveId(id);
        let removed = _.entries.orderedRemove(idx) ?? return false;
        removed.~init();
        if (was_active) {
            _.active_id.clearRetainingCapacity();
            _.has_active = false;
        }
        return true;
    }

    fn setCursor(*_, id: []const u8, cursor_val: u64?) {
        if (idx := _.indexOf(id)) _.entries.asMutSlice()[idx].cursor = cursor_val;
    }

    fn cursor(id: []const u8): u64? {
        if (idx := _.indexOf(id)) return _.entries.asSlice()[idx].cursor;
        return null;
    }

    fn markDirtyForPersist(*_, id: []const u8, now_ns: u64) {
        if (idx := _.indexOf(id)) {
            let sl = _.entries.asMutSlice();
            if (sl[idx].dirty_since_ns == null) sl[idx].dirty_since_ns = now_ns;
        }
    }

    /// Exports a persistable `DetachedTab` snapshot for `id`.
    fn exportSnapshot(*_, id: []const u8, now_ns: u64): (DetachedTab?) ! RaiiColError {
        const idx = _.indexOf(id) ?? return null;
        let sl = _.entries.asMutSlice();
        const cur = sl[idx].cursor;
        if (sl[idx].is_live && sl[idx].live_pane != null) {
            return snapshotPane(_.alloc, *sl[idx].live_pane.?, cur, _.config.max_persist_rows, now_ns)?;
        }
        if (sl[idx].detached != null) {
            return sl[idx].detached.?.clone(_.alloc, cur)?;
        }
        return null;
    }

    /// Returns a mutable pointer to a live tab's `PaneState`, or `null` if absent or detached.
    fn paneAtMut(*_, id: []const u8): (*PaneState)? {
        const idx = _.indexOf(id) ?? return null;
        let sl = _.entries.asMutSlice();
        if (!sl[idx].is_live || sl[idx].live_pane == null) return null;
        return *sl[idx].live_pane.?;
    }

    /// Ticks all live tabs, forwards outbound actions, compresses idle scrollback,
    /// and LRU-detaches idle background tabs beyond `config.max_warm_background`.
    fn tick(*_, now_ns: u64, out_actions: *TabActionList): WorkspaceTickReport ! RaiiColError {
        let compressed_pages: u64 = 0;
        let detached_count: u64 = 0;
        let detachable_bg: u64 = 0;
        const n = _.entries.length();

        let i: usize = 0;
        while (i < n) : (i += 1) {
            let sl = _.entries.asMutSlice();
            if (sl[i].is_live && sl[i].live_pane != null) {
                const active = _.has_active && std.mem.eql(u8, _.active_id.asSlice(), sl[i].id.asSlice());
                let tab_acts = PaneActionList.init(_.alloc);
                sl[i].live_pane.?.tick(now_ns, *tab_acts)?;
                compressed_pages += sl[i].live_pane.?.lastTickCompressedPages();
                if (!active && paneIsDetachable(*sl[i].live_pane.?)) {
                    detachable_bg += 1;
                }
                const a_sl = tab_acts.asSlice();
                let ai: usize = 0;
                while (ai < a_sl.len) : (ai += 1) {
                    out_actions.push(TabAction{
                        tab_id: OwnedBytes.fromSlice(_.alloc, sl[i].id.asSlice())?,
                        action: a_sl[ai].clone(_.alloc)?,
                    })?;
                }
            }
        }

        while (detachable_bg > _.config.max_warm_background) {
            let victim: usize? = null;
            let victim_ns: u64 = 0;
            let victim_seq: u64 = 0;
            let j: usize = 0;
            while (j < n) : (j += 1) {
                let sl = _.entries.asMutSlice();
                const active = _.has_active && std.mem.eql(u8, _.active_id.asSlice(), sl[j].id.asSlice());
                if (!active && sl[j].is_live && sl[j].live_pane != null && paneIsDetachable(*sl[j].live_pane.?)) {
                    const lf = sl[j].last_focused_ns;
                    if (elapsedReached(now_ns, lf, _.config.detach_after_ns)) {
                        const seq = sl[j].focus_seq;
                        const take = if (victim == null) true else (lf < victim_ns || (lf == victim_ns && seq < victim_seq));
                        if (take) {
                            victim = j;
                            victim_ns = lf;
                            victim_seq = seq;
                        }
                    }
                }
            }
            const v_idx = victim ?? break;
            let sl = _.entries.asMutSlice();
            const cur = sl[v_idx].cursor;
            let snap = snapshotPane(_.alloc, *sl[v_idx].live_pane.?, cur, _.config.max_persist_rows, now_ns)?;
            let old_p = move sl[v_idx].live_pane.?;
            sl[v_idx].live_pane = null;
            old_p.~init();
            sl[v_idx].detached = move snap;
            sl[v_idx].is_live = false;
            detached_count += 1;
            detachable_bg -= 1;
        }

        let persist_ready: u64 = 0;
        let k: usize = 0;
        while (k < n) : (k += 1) {
            if (since := _.entries.asSlice()[k].dirty_since_ns) {
                if (elapsedReached(now_ns, since, _.config.persist_debounce_ns)) persist_ready += 1;
            }
        }
        return WorkspaceTickReport{
            detached_count: detached_count,
            compressed_pages: compressed_pages,
            persist_ready_count: persist_ready,
        };
    }
}
