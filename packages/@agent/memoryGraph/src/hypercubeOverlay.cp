// Origin: Promoted from /data/dev/capchat/src/memory/scoped_memory.cp & CAPDUX_UNIVERSAL_AI_COPILOT_SPEC.md (MIT)
//
// @agent/memoryGraph/hypercubeOverlay — Pure-CP, Zero-FFI Hypercube v2 Core Coordinates,
// Zero-Trust RBAC Visibility, SQLite WAL/FTS5 Schema/Query Builders, and 8-Layer Skill Overlay Resolver.
// 100% Pure Safe CP Zero-FFI Strict-RAII: zero `unsafe`, zero `extern "c"`, zero raw allocators.

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

// ============================================================================
// 1. Errors, Constants & SQLite WAL/FTS5 Schema/Query Builders (Zero-FFI)
// ============================================================================

pub err HypercubeError {
    OutOfMemory,
    InvalidArgs,
    InvalidLayer,
    AccessDenied,
    NotFound,
}

// Semantic 64-bit Bit-Tag Flags for O(1) exact bitmask recall filtering
pub const TAG_BIT_SAFETY: u64 = 1 << 0;
pub const TAG_BIT_CONSTRAINT: u64 = 1 << 1;
pub const TAG_BIT_DESIGNATOR: u64 = 1 << 2;
pub const TAG_BIT_THERMAL: u64 = 1 << 3;
pub const TAG_BIT_POWER: u64 = 1 << 4;
pub const TAG_BIT_SCHEDULE: u64 = 1 << 5;
pub const TAG_BIT_COST: u64 = 1 << 6;
pub const TAG_BIT_RULE: u64 = 1 << 7;
pub const TAG_BIT_CROSS_APP: u64 = 1 << 8;

// Ranking invariants from CapDux Hypercube v2 Spec
pub const RANK_SYS_PINNED_SAFETY: i64 = 1000;
pub const RANK_EXACT_ENTITY: i64 = 500;
pub const RANK_GRAPH_1HOP_FLOOR: i64 = 380;
pub const RANK_PINNED_BOOST: i64 = 200;

/// Canonical SQLite WAL runtime pragmas for external SQLite persistence adapters.
pub const SQLITE_WAL_PRAGMAS: []const u8 =
    "PRAGMA journal_mode=WAL;\n" ++
    "PRAGMA synchronous=NORMAL;\n" ++
    "PRAGMA foreign_keys=ON;\n" ++
    "PRAGMA busy_timeout=5000;\n";

/// Canonical SQLite WAL + FTS5 schema DDL matching CapChat Hypercube v2 storage.
pub const SQLITE_HYPERCUBE_SCHEMA_DDL: []const u8 =
    "CREATE TABLE IF NOT EXISTS scoped_memories (\n" ++
    "  memory_id TEXT PRIMARY KEY,\n" ++
    "  scope_layer INTEGER NOT NULL,\n" ++
    "  scope_key TEXT NOT NULL,\n" ++
    "  org_id TEXT NOT NULL DEFAULT 'self',\n" ++
    "  owner_usr TEXT NOT NULL DEFAULT '',\n" ++
    "  vis TEXT NOT NULL DEFAULT 'prj',\n" ++
    "  role_acl TEXT NOT NULL DEFAULT '',\n" ++
    "  entity_id TEXT NOT NULL DEFAULT '',\n" ++
    "  subject TEXT NOT NULL DEFAULT '',\n" ++
    "  predicate TEXT NOT NULL DEFAULT '',\n" ++
    "  object_val TEXT NOT NULL DEFAULT '',\n" ++
    "  summary TEXT NOT NULL DEFAULT '',\n" ++
    "  pinned INTEGER NOT NULL DEFAULT 0,\n" ++
    "  confidence INTEGER NOT NULL DEFAULT 100,\n" ++
    "  source_seq INTEGER NOT NULL DEFAULT 0,\n" ++
    "  superseded_by TEXT NOT NULL DEFAULT '',\n" ++
    "  tier TEXT NOT NULL DEFAULT 'hot',\n" ++
    "  created_at INTEGER NOT NULL,\n" ++
    "  updated_at INTEGER NOT NULL\n" ++
    ");\n" ++
    "CREATE VIRTUAL TABLE IF NOT EXISTS scoped_memories_fts USING fts5(\n" ++
    "  memory_id UNINDEXED, scope_key UNINDEXED, entity_id, subject, object_val, summary\n" ++
    ");\n" ++
    "CREATE TABLE IF NOT EXISTS memory_edges (\n" ++
    "  org_id TEXT NOT NULL DEFAULT 'self',\n" ++
    "  prj_key TEXT NOT NULL DEFAULT '',\n" ++
    "  src_ent TEXT NOT NULL,\n" ++
    "  rel TEXT NOT NULL,\n" ++
    "  dst_ent TEXT NOT NULL,\n" ++
    "  weight INTEGER NOT NULL DEFAULT 100,\n" ++
    "  created_at INTEGER NOT NULL,\n" ++
    "  PRIMARY KEY(org_id, prj_key, src_ent, rel, dst_ent)\n" ++
    ");\n" ++
    "CREATE TABLE IF NOT EXISTS scoped_skills (\n" ++
    "  skill_id TEXT NOT NULL,\n" ++
    "  scope_layer INTEGER NOT NULL,\n" ++
    "  scope_key TEXT NOT NULL,\n" ++
    "  name TEXT NOT NULL,\n" ++
    "  manifest_json TEXT NOT NULL DEFAULT '{}',\n" ++
    "  enabled INTEGER NOT NULL DEFAULT 1,\n" ++
    "  priority INTEGER NOT NULL DEFAULT 50,\n" ++
    "  updated_at INTEGER NOT NULL,\n" ++
    "  PRIMARY KEY(skill_id, scope_layer, scope_key)\n" ++
    ");\n";

pub fn buildSqliteRememberSql(): []const u8 {
    return "INSERT OR REPLACE INTO scoped_memories(" ++
        "memory_id, scope_layer, scope_key, org_id, owner_usr, vis, role_acl, entity_id, " ++
        "subject, predicate, object_val, summary, pinned, confidence, source_seq, superseded_by, tier, created_at, updated_at" ++
        ") VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7, ?8, ?9, ?10, ?11, ?12, ?13, ?14, ?15, '', ?16, ?17, ?17)";
}

pub fn buildSqliteFtsInsertSql(): []const u8 {
    return "INSERT INTO scoped_memories_fts(memory_id, scope_key, entity_id, subject, object_val, summary) " ++
        "VALUES(?1, ?2, ?3, ?4, ?5, ?6)";
}

pub fn buildSqliteEdgeUpsertSql(): []const u8 {
    return "INSERT OR REPLACE INTO memory_edges(org_id, prj_key, src_ent, rel, dst_ent, weight, created_at) " ++
        "VALUES(?1, ?2, ?3, ?4, ?5, ?6, ?7)";
}

pub fn buildSqliteSkillResolveSql(): []const u8 {
    return "SELECT skill_id, scope_layer, scope_key, name, manifest_json, enabled, priority " ++
        "FROM scoped_skills WHERE " ++
        "(scope_layer = 0 AND scope_key = ?1) OR " ++
        "(scope_layer = 1 AND scope_key = ?2) OR " ++
        "(scope_layer = 2 AND scope_key = ?3) OR " ++
        "(scope_layer = 3 AND scope_key = ?4) OR " ++
        "(scope_layer = 4 AND scope_key = ?5) OR " ++
        "(scope_layer = 5 AND scope_key = ?6) OR " ++
        "(scope_layer = 6 AND scope_key = ?7) OR " ++
        "(scope_layer = 7 AND scope_key = ?8) " ++
        "ORDER BY scope_layer ASC, priority DESC";
}

pub fn buildSqliteRecallSql(alloc: std.mem.Allocator, has_fts_query: bool): OwnedBytes! {
    let sql = OwnedBytes.init(alloc);
    sql.appendSlice(
        "SELECT m.memory_id, m.scope_layer, m.scope_key, m.org_id, m.owner_usr, m.vis, m.role_acl, m.entity_id, " ++
        "m.subject, m.predicate, m.object_val, m.summary, m.pinned, m.confidence, m.source_seq, m.tier, " ++
        "(CASE WHEN m.scope_layer = 7 AND m.pinned = 1 THEN 1000 " ++
        "      WHEN m.entity_id != '' AND m.entity_id = ?9 THEN 500 " ++
        "      ELSE (CASE m.scope_layer WHEN 0 THEN 95 WHEN 1 THEN 90 WHEN 2 THEN 85 WHEN 4 THEN 80 WHEN 3 THEN 75 WHEN 5 THEN 65 WHEN 6 THEN 55 ELSE 50 END) + (m.pinned * 200) END) AS rank_score " ++
        "FROM scoped_memories m " ++
        "WHERE m.superseded_by = '' AND (" ++
        "  (m.scope_layer = 0 AND m.scope_key = ?1) OR " ++
        "  (m.scope_layer = 1 AND m.scope_key = ?2) OR " ++
        "  (m.scope_layer = 2 AND m.scope_key = ?3) OR " ++
        "  (m.scope_layer = 3 AND m.scope_key = ?4) OR " ++
        "  (m.scope_layer = 4 AND m.scope_key = ?5) OR " ++
        "  (m.scope_layer = 5 AND m.scope_key = ?6) OR " ++
        "  (m.scope_layer = 6 AND m.scope_key = ?7) OR " ++
        "  (m.scope_layer = 7 AND m.scope_key = ?8) OR " ++
        "  (m.org_id = ?5 AND m.entity_id != '' AND (?9 != '') AND m.entity_id IN (" ++
        "     SELECT dst_ent FROM memory_edges WHERE org_id = ?5 AND src_ent = ?9 " ++
        "     UNION SELECT src_ent FROM memory_edges WHERE org_id = ?5 AND dst_ent = ?9))" ++
        ") "
    ) catch return HypercubeError.OutOfMemory;
    if (has_fts_query) {
        sql.appendSlice(
            "AND (m.pinned = 1 OR (m.entity_id != '' AND m.entity_id = ?9) OR m.memory_id IN (SELECT memory_id FROM scoped_memories_fts WHERE scoped_memories_fts MATCH ?10)) "
        ) catch return HypercubeError.OutOfMemory;
    }
    sql.appendSlice("ORDER BY rank_score DESC, m.confidence DESC, m.updated_at DESC LIMIT 64") catch return HypercubeError.OutOfMemory;
    return sql;
}

// ============================================================================
// 2. 8-Layer Orthogonal Coordinates & Visibility Enums
// ============================================================================

pub enum ScopeLayer : u8 {
    Topic = 0,
    Scene = 1,
    Prj = 2,
    User = 3,
    Org = 4,
    App = 5,
    Dom = 6,
    Sys = 7,

    pub fn asIndex(): usize {
        return @intFromEnum(_) as usize;
    }

    pub fn layerName(): []const u8 {
        return switch (_) {
            .Topic => "topic",
            .Scene => "scene",
            .Prj => "prj",
            .User => "user",
            .Org => "org",
            .App => "app",
            .Dom => "dom",
            .Sys => "sys",
        };
    }

    pub fn shortPrefix(): []const u8 {
        return switch (_) {
            .Topic => "topic:",
            .Scene => "scene:",
            .Prj => "prj:",
            .User => "user:",
            .Org => "org:",
            .App => "app:",
            .Dom => "dom:",
            .Sys => "sys:",
        };
    }

    pub fn baseRank(): i64 {
        return switch (_) {
            .Topic => 95,
            .Scene => 90,
            .Prj => 85,
            .Org => 80,
            .User => 75,
            .App => 65,
            .Dom => 55,
            .Sys => 50,
        };
    }

    pub fn defaultVisibility(): Visibility {
        return switch (_) {
            .Sys, .Dom, .App => Visibility.Pub,
            .User => Visibility.Priv,
            .Org => Visibility.Org,
            .Prj, .Scene, .Topic => Visibility.Prj,
        };
    }

    pub static fn parse(raw: []const u8): ScopeLayer? {
        if (std.mem.eql(u8, raw, "top") || std.mem.eql(u8, raw, "topic") || std.mem.eql(u8, raw, "0")) return ScopeLayer.Topic;
        if (std.mem.eql(u8, raw, "scn") || std.mem.eql(u8, raw, "scene") || std.mem.eql(u8, raw, "1")) return ScopeLayer.Scene;
        if (std.mem.eql(u8, raw, "prj") || std.mem.eql(u8, raw, "project") || std.mem.eql(u8, raw, "2")) return ScopeLayer.Prj;
        if (std.mem.eql(u8, raw, "usr") || std.mem.eql(u8, raw, "user") || std.mem.eql(u8, raw, "3")) return ScopeLayer.User;
        if (std.mem.eql(u8, raw, "org") || std.mem.eql(u8, raw, "4")) return ScopeLayer.Org;
        if (std.mem.eql(u8, raw, "app") || std.mem.eql(u8, raw, "5")) return ScopeLayer.App;
        if (std.mem.eql(u8, raw, "dom") || std.mem.eql(u8, raw, "domain") || std.mem.eql(u8, raw, "industry") || std.mem.eql(u8, raw, "6")) return ScopeLayer.Dom;
        if (std.mem.eql(u8, raw, "sys") || std.mem.eql(u8, raw, "system") || std.mem.eql(u8, raw, "7")) return ScopeLayer.Sys;
        return null;
    }

    pub static fn fromIndex(idx: usize): ScopeLayer? {
        return switch (idx) {
            0 => ScopeLayer.Topic,
            1 => ScopeLayer.Scene,
            2 => ScopeLayer.Prj,
            3 => ScopeLayer.User,
            4 => ScopeLayer.Org,
            5 => ScopeLayer.App,
            6 => ScopeLayer.Dom,
            7 => ScopeLayer.Sys,
            else => null,
        };
    }
}

pub fn parseScopeLayer(raw: []const u8): i64 {
    if (layer := ScopeLayer.parse(raw)) {
        return layer.asIndex() as i64;
    }
    return -1;
}

pub fn scopeLayerName(layer_idx: i64): []const u8 {
    if (layer_idx < 0 || layer_idx > 7) return "unknown";
    if (layer := ScopeLayer.fromIndex(layer_idx as usize)) {
        return layer.layerName();
    }
    return "unknown";
}

pub enum Visibility : u8 {
    Priv = 0,
    Role = 1,
    Prj = 2,
    Org = 3,
    Pub = 4,

    pub fn visName(): []const u8 {
        return switch (_) {
            .Priv => "priv",
            .Role => "role",
            .Prj => "prj",
            .Org => "org",
            .Pub => "pub",
        };
    }

    pub static fn parse(raw: []const u8): Visibility? {
        if (std.mem.eql(u8, raw, "priv") || std.mem.eql(u8, raw, "private")) return Visibility.Priv;
        if (std.mem.eql(u8, raw, "role")) return Visibility.Role;
        if (std.mem.eql(u8, raw, "prj") || std.mem.eql(u8, raw, "project")) return Visibility.Prj;
        if (std.mem.eql(u8, raw, "org")) return Visibility.Org;
        if (std.mem.eql(u8, raw, "pub") || std.mem.eql(u8, raw, "public")) return Visibility.Pub;
        return null;
    }
}

pub enum MemoryTier : u8 {
    Hot = 0,
    Warm = 1,
    Cold = 2,

    pub fn tierName(): []const u8 {
        return switch (_) {
            .Hot => "hot",
            .Warm => "warm",
            .Cold => "cold",
        };
    }

    pub static fn parse(raw: []const u8): MemoryTier {
        if (std.mem.eql(u8, raw, "warm")) return MemoryTier.Warm;
        if (std.mem.eql(u8, raw, "cold")) return MemoryTier.Cold;
        return MemoryTier.Hot;
    }
}

pub enum OverlayCascadeMode : u8 {
    /// CapChat default: Topic > Scene > Prj > User > Org > App > Dom > Sys
    ScopedSpecificFirst = 0,
    /// User-personal top: User > Scene > Prj > Topic > Org > App > Dom > Sys
    UserOverrideTop = 1,
}

/// 3-Axis × 8-Layer Orthogonal Coordinate Point in the Memory Hypercube.
pub struct HypercubeCoord {
    // Identity & Organization Axis
    user_key: []const u8 = "",
    role: []const u8 = "member",
    org_id: []const u8 = "self",
    // Domain & Application Axis
    sys_key: []const u8 = "capdux_core",
    dom_key: []const u8 = "",
    app_key: []const u8 = "",
    // Artifact & Topic Axis
    prj_key: []const u8 = "",
    scene_key: []const u8 = "",
    topic_key: []const u8 = "",
    entity_id: []const u8 = "",

    pub fn scopeKeyForLayer(layer: ScopeLayer): []const u8 {
        return switch (layer) {
            .Topic => _.topic_key,
            .Scene => _.scene_key,
            .Prj => _.prj_key,
            .User => _.user_key,
            .Org => _.org_id,
            .App => _.app_key,
            .Dom => _.dom_key,
            .Sys => _.sys_key,
        };
    }

    pub fn matchesScope(layer: ScopeLayer, scope_key: []const u8): bool {
        if (scope_key.len == 0) return false;
        const target = _.scopeKeyForLayer(layer);
        return target.len > 0 && std.mem.eql(u8, target, scope_key);
    }

    pub fn toAccessContext(): AccessContext {
        return AccessContext {
            org_id: if (_.org_id.len > 0) _.org_id else "self",
            user_key: _.user_key,
            role: if (_.role.len > 0) _.role else "member",
            prj_key: _.prj_key,
            is_system_admin: false,
        };
    }

    pub fn formatCanonicalUri(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        const eff_org = if (_.org_id.len > 0) _.org_id else "self";
        const eff_role = if (_.role.len > 0) _.role else "member";
        const eff_sys = if (_.sys_key.len > 0) _.sys_key else "capdux_core";
        out.appendFmt(
            "org:{s}|role:{s}|usr:{s}|sys:{s}|dom:{s}|app:{s}|prj:{s}|scn:{s}|top:{s}|ent:{s}",
            .{ eff_org, eff_role, _.user_key, eff_sys, _.dom_key, _.app_key, _.prj_key, _.scene_key, _.topic_key, _.entity_id },
        ) catch return HypercubeError.OutOfMemory;
        return out;
    }

    pub static fn parseCanonicalUri(uri: []const u8): HypercubeCoord {
        let coord = HypercubeCoord {};
        let start: usize = 0;
        while (start <= uri.len) {
            let end = start;
            while (end < uri.len && uri[end] != '|') : (end += 1) {}
            const seg = std.mem.trim(u8, uri[start..end], " \t");
            if (colon := std.mem.indexOfScalar(u8, seg, ':')) {
                const k = seg[0..colon];
                const v = seg[colon + 1 ..];
                if (std.mem.eql(u8, k, "org")) {
                    coord.org_id = v;
                } else if (std.mem.eql(u8, k, "role")) {
                    coord.role = v;
                } else if (std.mem.eql(u8, k, "usr") || std.mem.eql(u8, k, "user")) {
                    coord.user_key = v;
                } else if (std.mem.eql(u8, k, "sys") || std.mem.eql(u8, k, "system")) {
                    coord.sys_key = v;
                } else if (std.mem.eql(u8, k, "dom") || std.mem.eql(u8, k, "domain")) {
                    coord.dom_key = v;
                } else if (std.mem.eql(u8, k, "app")) {
                    coord.app_key = v;
                } else if (std.mem.eql(u8, k, "prj") || std.mem.eql(u8, k, "project")) {
                    coord.prj_key = v;
                } else if (std.mem.eql(u8, k, "scn") || std.mem.eql(u8, k, "scene")) {
                    coord.scene_key = v;
                } else if (std.mem.eql(u8, k, "top") || std.mem.eql(u8, k, "topic")) {
                    coord.topic_key = v;
                } else if (std.mem.eql(u8, k, "ent") || std.mem.eql(u8, k, "entity")) {
                    coord.entity_id = v;
                }
            }
            if (end >= uri.len) break;
            start = end + 1;
        }
        return coord;
    }
}

pub fn formatCanonicalLayerKey(alloc: std.mem.Allocator, layer: ScopeLayer, scope_key: []const u8): OwnedBytes! {
    let out = OwnedBytes.init(alloc);
    out.appendSlice(layer.shortPrefix()) catch return HypercubeError.OutOfMemory;
    out.appendSlice(scope_key) catch return HypercubeError.OutOfMemory;
    return out;
}

// ============================================================================
// 3. Zero-Trust RBAC Visibility (`AccessContext`, `canRead`, `canWrite`)
// ============================================================================

pub struct AccessContext {
    org_id: []const u8 = "self",
    user_key: []const u8 = "",
    role: []const u8 = "member",
    prj_key: []const u8 = "",
    is_system_admin: bool = false,
}

pub struct VisibilityDecision {
    allowed: bool,
    reason: []const u8,
}

pub fn csvHasToken(csv: []const u8, needle: []const u8): bool {
    if (csv.len == 0 || needle.len == 0) return false;
    let start: usize = 0;
    while (start <= csv.len) {
        let end = start;
        while (end < csv.len && csv[end] != ',') : (end += 1) {}
        const seg = std.mem.trim(u8, csv[start..end], " \t");
        if (std.mem.eql(u8, seg, needle)) return true;
        if (end >= csv.len) break;
        start = end + 1;
    }
    return false;
}

pub fn isElevatedRole(role: []const u8): bool {
    return std.mem.eql(u8, role, "boss") || std.mem.eql(u8, role, "admin");
}

pub fn evaluateReadDecision(
    access: AccessContext,
    vis: Visibility,
    row_org: []const u8,
    owner_usr: []const u8,
    role_acl: []const u8,
): VisibilityDecision {
    if (vis == .Pub) {
        return VisibilityDecision { allowed: true, reason: "public" };
    }
    if (vis == .Priv) {
        if (owner_usr.len > 0 && access.user_key.len > 0 && std.mem.eql(u8, owner_usr, access.user_key)) {
            return VisibilityDecision { allowed: true, reason: "private_owner" };
        }
        return VisibilityDecision { allowed: false, reason: "private_owner_mismatch" };
    }
    if (row_org.len == 0 || access.org_id.len == 0 || !std.mem.eql(u8, row_org, access.org_id)) {
        return VisibilityDecision { allowed: false, reason: "cross_org_denied" };
    }
    if (vis == .Role) {
        if (access.is_system_admin || isElevatedRole(access.role)) {
            return VisibilityDecision { allowed: true, reason: "role_elevated" };
        }
        if (csvHasToken(role_acl, access.role)) {
            return VisibilityDecision { allowed: true, reason: "role_acl_match" };
        }
        return VisibilityDecision { allowed: false, reason: "role_acl_denied" };
    }
    if (vis == .Prj) {
        return VisibilityDecision { allowed: true, reason: "same_org_project" };
    }
    return VisibilityDecision { allowed: true, reason: "same_org_shared" };
}

pub fn canRead(
    access: AccessContext,
    vis: Visibility,
    row_org: []const u8,
    owner_usr: []const u8,
    role_acl: []const u8,
): bool {
    return evaluateReadDecision(access, vis, row_org, owner_usr, role_acl).allowed;
}

pub fn canWrite(
    access: AccessContext,
    layer: ScopeLayer,
    vis: Visibility,
    row_org: []const u8,
    owner_usr: []const u8,
    role_acl: []const u8,
): bool {
    if (vis == .Pub || layer == .Sys || layer == .Dom || layer == .App) {
        return access.is_system_admin || isElevatedRole(access.role);
    }
    if (vis == .Priv) {
        if (access.user_key.len == 0) return false;
        return owner_usr.len == 0 || std.mem.eql(u8, owner_usr, access.user_key);
    }
    if (row_org.len == 0 || access.org_id.len == 0 || !std.mem.eql(u8, row_org, access.org_id)) {
        return false;
    }
    if (vis == .Role) {
        return access.is_system_admin || isElevatedRole(access.role) || csvHasToken(role_acl, access.role);
    }
    if (vis == .Org || layer == .Org) {
        return access.is_system_admin || isElevatedRole(access.role) || std.mem.eql(u8, access.role, "lead");
    }
    return true;
}

// ============================================================================
// 4. Shared JSON Formatting & Shallow Overlay Merger Helpers
// ============================================================================

pub fn appendJsonEscaped(out: *OwnedBytes, raw: []const u8): ! {
    out.appendByte('"') catch return HypercubeError.OutOfMemory;
    let i: usize = 0;
    while (i < raw.len) : (i += 1) {
        const c = raw[i];
        if (c == '"') {
            out.appendSlice("\\\"") catch return HypercubeError.OutOfMemory;
        } else if (c == '\\') {
            out.appendSlice("\\\\") catch return HypercubeError.OutOfMemory;
        } else if (c == '\n') {
            out.appendSlice("\\n") catch return HypercubeError.OutOfMemory;
        } else if (c == '\r') {
            out.appendSlice("\\r") catch return HypercubeError.OutOfMemory;
        } else if (c == '\t') {
            out.appendSlice("\\t") catch return HypercubeError.OutOfMemory;
        } else {
            out.appendByte(c) catch return HypercubeError.OutOfMemory;
        }
    }
    out.appendByte('"') catch return HypercubeError.OutOfMemory;
}

pub fn appendJsonStrField(out: *OwnedBytes, key: []const u8, val: []const u8, leading_comma: bool): ! {
    if (leading_comma) out.appendByte(',') catch return HypercubeError.OutOfMemory;
    appendJsonEscaped(out, key)?;
    out.appendByte(':') catch return HypercubeError.OutOfMemory;
    appendJsonEscaped(out, val)?;
}

pub fn appendJsonIntField(out: *OwnedBytes, key: []const u8, val: i64, leading_comma: bool): ! {
    if (leading_comma) out.appendByte(',') catch return HypercubeError.OutOfMemory;
    appendJsonEscaped(out, key)?;
    out.appendFmt(":{d}", .{val}) catch return HypercubeError.OutOfMemory;
}

pub fn appendJsonBoolField(out: *OwnedBytes, key: []const u8, val: bool, leading_comma: bool): ! {
    if (leading_comma) out.appendByte(',') catch return HypercubeError.OutOfMemory;
    appendJsonEscaped(out, key)?;
    out.appendSlice(if (val) ":true" else ":false") catch return HypercubeError.OutOfMemory;
}

fn parseShallowJsonObjectInto(
    alloc: std.mem.Allocator,
    json_src: []const u8,
    keys_order: *ManagedVec<OwnedBytes>,
    kv_map: *ManagedStringMap<OwnedBytes>,
): ! {
    const trimmed = std.mem.trim(u8, json_src, " \t\n\r");
    if (trimmed.len < 2 || trimmed[0] != '{' || trimmed[trimmed.len - 1] != '}') return;
    let i: usize = 1;
    const end = trimmed.len - 1;
    while (i < end) {
        while (i < end && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r' || trimmed[i] == ',')) : (i += 1) {}
        if (i >= end || trimmed[i] != '"') break;
        i += 1;
        const k_start = i;
        while (i < end && trimmed[i] != '"') {
            if (trimmed[i] == '\\' && i + 1 < end) i += 1;
            i += 1;
        }
        const key_slice = trimmed[k_start..i];
        if (i < end && trimmed[i] == '"') i += 1;
        while (i < end && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r')) : (i += 1) {}
        if (i >= end || trimmed[i] != ':') break;
        i += 1;
        while (i < end && (trimmed[i] == ' ' || trimmed[i] == '\t' || trimmed[i] == '\n' || trimmed[i] == '\r')) : (i += 1) {}
        if (i >= end) break;

        const v_start = i;
        if (trimmed[i] == '"') {
            i += 1;
            while (i < end && trimmed[i] != '"') {
                if (trimmed[i] == '\\' && i + 1 < end) i += 1;
                i += 1;
            }
            if (i < end && trimmed[i] == '"') i += 1;
        } else if (trimmed[i] == '{' || trimmed[i] == '[') {
            const open_ch = trimmed[i];
            const close_ch: u8 = if (open_ch == '{') '}' else ']';
            let depth: usize = 0;
            let in_str = false;
            while (i < end) {
                const ch = trimmed[i];
                if (ch == '"' && (i == 0 || trimmed[i - 1] != '\\')) {
                    in_str = !in_str;
                } else if (!in_str) {
                    if (ch == open_ch) {
                        depth += 1;
                    } else if (ch == close_ch) {
                        depth -= 1;
                        if (depth == 0) {
                            i += 1;
                            break;
                        }
                    }
                }
                i += 1;
            }
        } else {
            while (i < end && trimmed[i] != ',' && trimmed[i] != '}' && trimmed[i] != ' ' && trimmed[i] != '\t' && trimmed[i] != '\n' && trimmed[i] != '\r') : (i += 1) {}
        }
        const val_slice = std.mem.trim(u8, trimmed[v_start..i], " \t\n\r");
        if (key_slice.len > 0 && val_slice.len > 0) {
            let owned_val = OwnedBytes.fromSlice(alloc, val_slice) catch return HypercubeError.OutOfMemory;
            if (existing_ptr := kv_map.getPtr(key_slice)) {
                existing_ptr.*.~init();
                existing_ptr.* = move owned_val;
            } else {
                let owned_key = OwnedBytes.fromSlice(alloc, key_slice) catch return HypercubeError.OutOfMemory;
                keys_order.push(move owned_key) catch return HypercubeError.OutOfMemory;
                kv_map.put(key_slice, move owned_val) catch return HypercubeError.OutOfMemory;
            }
        }
    }
}

fn freeStringOwnedMap(kv_map: *ManagedStringMap<OwnedBytes>) {
    let slot: usize = 0;
    const n = kv_map.slotCount();
    while (slot < n) : (slot += 1) {
        if (kv_map.isOccupied(slot)) {
            kv_map.valuePtrAt(slot).* .~init();
        }
    }
    kv_map.~init();
}

// ============================================================================
// 5. 8-Layer Skill Overlay Resolver
// ============================================================================

pub struct SkillOverlayInput {
    skill_id: []const u8,
    layer: ScopeLayer,
    scope_key: []const u8,
    name: []const u8,
    manifest_json: []const u8 = "{}",
    role_acl: []const u8 = "",
    enabled: bool = true,
    priority: i64 = 50,
    updated_at: i64 = 0,
}

pub struct ResolvedSkillItem {
    skill_id: OwnedBytes,
    winning_layer: ScopeLayer,
    winning_scope_key: OwnedBytes,
    name: OwnedBytes,
    merged_manifest_json: OwnedBytes,
    cascade_trace: OwnedBytes,
    layers_merged: usize,
    priority: i64,

    pub fn deinit(*_) {
        _.skill_id.~init();
        _.winning_scope_key.~init();
        _.name.~init();
        _.merged_manifest_json.~init();
        _.cascade_trace.~init();
    }
}

pub struct SkillResolution {
    skills: ManagedVec<ResolvedSkillItem>,
    disabled_count: usize = 0,
    blocked_by_role: usize = 0,

    pub fn count(): usize {
        return _.skills.len;
    }

    pub fn findIndexById(skill_id: []const u8): usize? {
        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            if (std.mem.eql(u8, _.skills.items[i].skill_id.asSlice(), skill_id)) {
                return i;
            }
        }
        return null;
    }

    pub fn toJson(alloc: std.mem.Allocator): OwnedBytes! {
        let out = OwnedBytes.init(alloc);
        out.appendSlice("{\"ok\":true") catch return HypercubeError.OutOfMemory;
        appendJsonIntField(*out, "count", _.skills.len as i64, true)?;
        appendJsonIntField(*out, "disabled_count", _.disabled_count as i64, true)?;
        appendJsonIntField(*out, "blocked_by_role", _.blocked_by_role as i64, true)?;
        out.appendSlice(",\"skills\":[") catch return HypercubeError.OutOfMemory;
        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            const sk = &_.skills.items[i];
            if (i > 0) out.appendByte(',') catch return HypercubeError.OutOfMemory;
            out.appendByte('{') catch return HypercubeError.OutOfMemory;
            appendJsonStrField(*out, "skill_id", sk.skill_id.asSlice(), false)?;
            appendJsonStrField(*out, "layer", sk.winning_layer.layerName(), true)?;
            appendJsonStrField(*out, "scope_key", sk.winning_scope_key.asSlice(), true)?;
            appendJsonStrField(*out, "name", sk.name.asSlice(), true)?;
            appendJsonStrField(*out, "cascade_trace", sk.cascade_trace.asSlice(), true)?;
            appendJsonIntField(*out, "layers_merged", sk.layers_merged as i64, true)?;
            appendJsonIntField(*out, "priority", sk.priority, true)?;
            out.appendSlice(",\"manifest\":") catch return HypercubeError.OutOfMemory;
            out.appendSlice(sk.merged_manifest_json.asSlice()) catch return HypercubeError.OutOfMemory;
            out.appendByte('}') catch return HypercubeError.OutOfMemory;
        }
        out.appendSlice("]}") catch return HypercubeError.OutOfMemory;
        return out;
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            _.skills.items[i].deinit();
        }
        _.skills.~init();
    }
}

struct SkillOverlayRecord {
    skill_id: OwnedBytes,
    layer: ScopeLayer,
    scope_key: OwnedBytes,
    name: OwnedBytes,
    manifest_json: OwnedBytes,
    role_acl: OwnedBytes,
    enabled: bool,
    priority: i64,
    updated_at: i64,

    fn deinit(*_) {
        _.skill_id.~init();
        _.scope_key.~init();
        _.name.~init();
        _.manifest_json.~init();
        _.role_acl.~init();
    }
}

pub struct SkillOverlayResolver {
    alloc: std.mem.Allocator,
    skills: ManagedVec<SkillOverlayRecord>,

    pub static fn init(alloc: std.mem.Allocator): SkillOverlayResolver {
        return SkillOverlayResolver {
            alloc: alloc,
            skills: ManagedVec<SkillOverlayRecord>.init(alloc),
        };
    }

    pub fn deinit(*_) {
        _.~init();
    }

    ~init() {
        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            _.skills.items[i].deinit();
        }
        _.skills.~init();
    }

    pub fn count(): usize {
        return _.skills.len;
    }

    pub static fn overlayWeight(layer: ScopeLayer, mode: OverlayCascadeMode): u8 {
        return switch (mode) {
            .ScopedSpecificFirst => switch (layer) {
                .Sys => 0,
                .Dom => 1,
                .App => 2,
                .Org => 3,
                .User => 4,
                .Prj => 5,
                .Scene => 6,
                .Topic => 7,
            },
            .UserOverrideTop => switch (layer) {
                .Sys => 0,
                .Dom => 1,
                .App => 2,
                .Org => 3,
                .Topic => 4,
                .Prj => 5,
                .Scene => 6,
                .User => 7,
            },
        };
    }

    pub fn register(*_, input: SkillOverlayInput): ! {
        if (input.skill_id.len == 0 || input.scope_key.len == 0 || input.name.len == 0) {
            return HypercubeError.InvalidArgs;
        }
        const manifest = if (input.manifest_json.len > 0) input.manifest_json else "{}";
        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            const sk = &_.skills.items[i];
            if (std.mem.eql(u8, sk.skill_id.asSlice(), input.skill_id) &&
                sk.layer == input.layer &&
                std.mem.eql(u8, sk.scope_key.asSlice(), input.scope_key))
            {
                _.skills.items[i].name.clear();
                _.skills.items[i].name.appendSlice(input.name) catch return HypercubeError.OutOfMemory;
                _.skills.items[i].manifest_json.clear();
                _.skills.items[i].manifest_json.appendSlice(manifest) catch return HypercubeError.OutOfMemory;
                _.skills.items[i].role_acl.clear();
                _.skills.items[i].role_acl.appendSlice(input.role_acl) catch return HypercubeError.OutOfMemory;
                _.skills.items[i].enabled = input.enabled;
                _.skills.items[i].priority = input.priority;
                _.skills.items[i].updated_at = input.updated_at;
                return;
            }
        }
        let skill_id = OwnedBytes.fromSlice(_.alloc, input.skill_id) catch return HypercubeError.OutOfMemory;
        let scope_key = OwnedBytes.fromSlice(_.alloc, input.scope_key) catch return HypercubeError.OutOfMemory;
        let name = OwnedBytes.fromSlice(_.alloc, input.name) catch return HypercubeError.OutOfMemory;
        let manifest_owned = OwnedBytes.fromSlice(_.alloc, manifest) catch return HypercubeError.OutOfMemory;
        let role_acl = OwnedBytes.fromSlice(_.alloc, input.role_acl) catch return HypercubeError.OutOfMemory;
        _.skills.push(SkillOverlayRecord {
            skill_id: move skill_id,
            layer: input.layer,
            scope_key: move scope_key,
            name: move name,
            manifest_json: move manifest_owned,
            role_acl: move role_acl,
            enabled: input.enabled,
            priority: input.priority,
            updated_at: input.updated_at,
        }) catch return HypercubeError.OutOfMemory;
    }

    pub fn resolve(
        out_alloc: std.mem.Allocator,
        coord: HypercubeCoord,
        mode: OverlayCascadeMode,
    ): SkillResolution! {
        let matched = ManagedVec<usize>.init(out_alloc);
        defer matched.~init();
        let blocked_by_role: usize = 0;

        let i: usize = 0;
        while (i < _.skills.len) : (i += 1) {
            const sk = &_.skills.items[i];
            if (!coord.matchesScope(sk.layer, sk.scope_key.asSlice())) continue;
            if (sk.role_acl.len > 0) {
                const eff_role = if (coord.role.len > 0) coord.role else "member";
                if (!isElevatedRole(eff_role) && !csvHasToken(sk.role_acl.asSlice(), eff_role)) {
                    blocked_by_role += 1;
                    continue;
                }
            }
            matched.push(i) catch return HypercubeError.OutOfMemory;
        }

        // Sort base-to-top (lowest precedence first, highest precedence last)
        let a: usize = 0;
        while (a < matched.len) : (a += 1) {
            let lowest = a;
            let b = a + 1;
            while (b < matched.len) : (b += 1) {
                const sb = &_.skills.items[matched.items[b]];
                const sl = &_.skills.items[matched.items[lowest]];
                const wb = SkillOverlayResolver.overlayWeight(sb.layer, mode);
                const wl = SkillOverlayResolver.overlayWeight(sl.layer, mode);
                const earlier = (wb < wl) ||
                    (wb == wl && sb.priority < sl.priority) ||
                    (wb == wl && sb.priority == sl.priority && sb.updated_at < sl.updated_at);
                if (earlier) lowest = b;
            }
            if (lowest != a) {
                const tmp = matched.items[a];
                matched.items[a] = matched.items[lowest];
                matched.items[lowest] = tmp;
            }
        }

        let seen_ids = ManagedStringMap<i64>.init(out_alloc);
        defer seen_ids.~init();
        let out_skills = ManagedVec<ResolvedSkillItem>.init(out_alloc);
        let disabled_count: usize = 0;

        let rev: usize = matched.len;
        while (rev > 0) {
            rev -= 1;
            const win_rec = &_.skills.items[matched.items[rev]];
            const sid = win_rec.skill_id.asSlice();
            if (seen_ids.get(sid) != null) continue;
            seen_ids.put(sid, 1) catch return HypercubeError.OutOfMemory;

            if (!win_rec.enabled) {
                disabled_count += 1;
                continue;
            }

            let keys_order = ManagedVec<OwnedBytes>.init(out_alloc);
            let kv_map = ManagedStringMap<OwnedBytes>.init(out_alloc);
            defer {
                let ki: usize = 0;
                while (ki < keys_order.len) : (ki += 1) {
                    keys_order.items[ki].~init();
                }
                keys_order.~init();
                freeStringOwnedMap(*kv_map);
            }

            let trace = OwnedBytes.init(out_alloc);
            let layers_merged: usize = 0;
            let k: usize = 0;
            while (k < matched.len) : (k += 1) {
                const rec = &_.skills.items[matched.items[k]];
                if (!std.mem.eql(u8, rec.skill_id.asSlice(), sid)) continue;
                if (layers_merged > 0) trace.appendSlice("->") catch return HypercubeError.OutOfMemory;
                trace.appendSlice(rec.layer.layerName()) catch return HypercubeError.OutOfMemory;
                layers_merged += 1;
                parseShallowJsonObjectInto(out_alloc, rec.manifest_json.asSlice(), *keys_order, *kv_map)?;
            }

            let merged_json = OwnedBytes.init(out_alloc);
            if (keys_order.len == 0) {
                merged_json.appendSlice(win_rec.manifest_json.asSlice()) catch return HypercubeError.OutOfMemory;
            } else {
                merged_json.appendByte('{') catch return HypercubeError.OutOfMemory;
                let ki: usize = 0;
                while (ki < keys_order.len) : (ki += 1) {
                    const ks = keys_order.items[ki].asSlice();
                    if (val_ptr := kv_map.get(ks)) {
                        if (ki > 0) merged_json.appendByte(',') catch return HypercubeError.OutOfMemory;
                        appendJsonEscaped(*merged_json, ks)?;
                        merged_json.appendByte(':') catch return HypercubeError.OutOfMemory;
                        merged_json.appendSlice(val_ptr.asSlice()) catch return HypercubeError.OutOfMemory;
                    }
                }
                merged_json.appendByte('}') catch return HypercubeError.OutOfMemory;
            }

            let sid_c = OwnedBytes.fromSlice(out_alloc, sid) catch return HypercubeError.OutOfMemory;
            let sk_c = OwnedBytes.fromSlice(out_alloc, win_rec.scope_key.asSlice()) catch return HypercubeError.OutOfMemory;
            let name_c = OwnedBytes.fromSlice(out_alloc, win_rec.name.asSlice()) catch return HypercubeError.OutOfMemory;
            out_skills.push(ResolvedSkillItem {
                skill_id: move sid_c,
                winning_layer: win_rec.layer,
                winning_scope_key: move sk_c,
                name: move name_c,
                merged_manifest_json: move merged_json,
                cascade_trace: move trace,
                layers_merged: layers_merged,
                priority: win_rec.priority,
            }) catch return HypercubeError.OutOfMemory;
        }

        return SkillResolution {
            skills: move out_skills,
            disabled_count: disabled_count,
            blocked_by_role: blocked_by_role,
        };
    }
}
