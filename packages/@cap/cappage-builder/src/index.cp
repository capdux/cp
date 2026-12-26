// Origin: /data/dev/capcode/src/cappage/builder.cp (CapCode v2.6.0, upstreamed via task-capcode-20261227-cp-ecosystem-upstream-v2 on 2026-12-27)
// @cap/cappage-builder — Declarative CapPage Card / Page / App Scaffolder, Contract Validator & PWA Bundler
// Implements all 6 CapPage builder tools aligned with CapPage CARD_SPEC_LLMS & capdux.org for Dux / Capdux Container:
//   1. scaffoldCard         — L1 JSON Card or L2 ESM Code Card (defineCard + scoped CSS tokens)
//   2. scaffoldPage         — Routeable Page unit (definePage + lifecycle + scoped CSS)
//   3. checkCapPageArtifact — Static contract & sandbox audit (ID, forbidden globals, CSS isolation)
//   4. composeApp           — Declarative App router & multi-Card/Page composition
//   5. buildPreviewBundle   — Zero-build ESM hot-swap manifest for <100ms live preview
//   6. publishPwa           — Installable SPA/PWA bundle (manifest.json, sw.js, index.html, <user>.capdux.app)
// 100% Pure Safe CP (Strict-RAII compliant, zero FFI, zero unsafe, zero manual heap frees).

const std = @import("std");
import { OwnedBytes, ManagedVec, ManagedStringMap } from "cap:col";

// ============================================================================
// 1. Errors, Core Domain Enums & Artifact Validators
// ============================================================================

pub err CapPageError {
    OutOfMemory,
    InvalidArtifactId,
    InvalidArgument,
    UnsafePath,
    WorkspaceWriteFailed,
    CheckFailed,
}

/// CapPage composable software artifact unit.
pub enum ArtifactKind {
    Card,
    Page,
    App,
}

pub fn artifactKindName(kind: ArtifactKind): []const u8 {
    return switch (kind) {
        ArtifactKind.Card => "card",
        ArtifactKind.Page => "page",
        ArtifactKind.App => "app",
    };
}

/// Validates Card / Page / App identifier (3..64 chars, lowercase alphanumeric with '-' or '_', alphanumeric ends).
pub fn isValidArtifactId(id: []const u8): bool {
    if (id.len < 3 || id.len > 64) {
        return false;
    }
    const first = id[0];
    const last = id[id.len - 1];
    const first_ok = (first >= 'a' && first <= 'z') || (first >= '0' && first <= '9');
    const last_ok = (last >= 'a' && last <= 'z') || (last >= '0' && last <= '9');
    if (!first_ok || !last_ok) {
        return false;
    }
    let i: usize = 0;
    while (i < id.len) : (i += 1) {
        const c = id[i];
        const is_lower = c >= 'a' && c <= 'z';
        const is_digit = c >= '0' && c <= '9';
        const is_sep = c == '-' || c == '_';
        if (!is_lower && !is_digit && !is_sep) {
            return false;
        }
    }
    return true;
}

/// Validates that `rel_path` is a safe relative workspace path (no leading `/`, `\\`, NUL/control, or `..` segments).
pub fn isSafeRelativePath(rel_path: []const u8): bool {
    if (rel_path.len == 0 || rel_path[0] == '/' || rel_path[0] == '\\') return false;
    let i: usize = 0;
    while (i < rel_path.len) : (i += 1) {
        const c = rel_path[i];
        if (c == 0 || c == '\\' || c == '\r' || c == '\n') return false;
    }
    let seg_start: usize = 0;
    let pos: usize = 0;
    while (pos <= rel_path.len) : (pos += 1) {
        if (pos == rel_path.len || rel_path[pos] == '/') {
            const seg = rel_path[seg_start..pos];
            if (seg.len == 0 || std.mem.eql(u8, seg, ".") || std.mem.eql(u8, seg, "..")) {
                return false;
            }
            seg_start = pos + 1;
        }
    }
    return true;
}

fn isValidTenantId(tenant_id: []const u8): bool {
    if (tenant_id.len == 0 || tenant_id.len > 128) return false;
    let i: usize = 0;
    while (i < tenant_id.len) : (i += 1) {
        const c = tenant_id[i];
        if (c == 0 || c == '\n' || c == '\r' || c == '/' || c == '\\') return false;
    }
    return true;
}

fn containsSub(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

// ============================================================================
// 2. CapPageWorkspace — Multi-Tenant Isolated In-Memory Artifact Store
// ============================================================================

pub struct WorkspaceFileEntry {
    pub content: OwnedBytes,
    pub updated_at_ms: i64 = 0,
    pub active: bool = true,

    pub fn contentSlice(): []const u8 {
        return _.content.asSlice();
    }

    pub fn deinit(*_) {
        if (_.active) {
            _.content.deinit();
            _.active = false;
        }
    }
}

/// Self-contained, multi-tenant Strict-RAII virtual workspace for CapPage artifact scaffolding & bundling.
pub struct CapPageWorkspace {
    alloc: std.mem.Allocator,
    files: ManagedStringMap<WorkspaceFileEntry>,
    active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): CapPageWorkspace {
        return CapPageWorkspace {
            alloc: alloc,
            files: ManagedStringMap<WorkspaceFileEntry>.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            const slots = _.files.slotCount();
            let s: usize = 0;
            while (s < slots) : (s += 1) {
                if (_.files.isOccupied(s)) {
                    _.files.valuePtrAt(s).deinit();
                }
            }
            _.files.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    fn makeScopedKey(tenant_id: []const u8, rel_path: []const u8): OwnedBytes ! CapPageError {
        if (!isValidTenantId(tenant_id)) return CapPageError.InvalidArgument;
        if (!isSafeRelativePath(rel_path)) return CapPageError.UnsafePath;
        let key = OwnedBytes.init(_.alloc);
        errdefer key.deinit();
        key.appendSlice(tenant_id) catch return CapPageError.OutOfMemory;
        key.appendByte('\n') catch return CapPageError.OutOfMemory;
        key.appendSlice(rel_path) catch return CapPageError.OutOfMemory;
        return key;
    }

    /// Writes or overwrites a file inside a tenant's isolated workspace.
    pub fn seedFile(
        *_,
        tenant_id: []const u8,
        rel_path: []const u8,
        content: []const u8,
        now_ms: i64,
    ): void ! CapPageError {
        let key = _.makeScopedKey(tenant_id, rel_path) catch |e| return e;
        defer key.deinit();

        let owned = OwnedBytes.fromSlice(_.alloc, content) catch return CapPageError.OutOfMemory;
        errdefer owned.deinit();

        if (prev := _.files.getPtr(key.asSlice())) {
            prev.deinit();
        }
        let entry = WorkspaceFileEntry {
            content: move owned,
            updated_at_ms: now_ms,
            active: true,
        };
        _.files.put(key.asSlice(), move entry) catch return CapPageError.OutOfMemory;
    }

    /// Reads raw file contents from a tenant's workspace (zero-copy view).
    pub fn readFile(*_, tenant_id: []const u8, rel_path: []const u8): ([]const u8)? {
        let key = _.makeScopedKey(tenant_id, rel_path) catch return null;
        defer key.deinit();
        if (entry := _.files.getPtr(key.asSlice())) {
            return entry.contentSlice();
        }
        return null;
    }

    pub fn hasFile(tenant_id: []const u8, rel_path: []const u8): bool {
        let key = _.makeScopedKey(tenant_id, rel_path) catch return false;
        defer key.deinit();
        return _.files.contains(key.asSlice());
    }

    pub fn deleteFile(*_, tenant_id: []const u8, rel_path: []const u8): bool {
        let key = _.makeScopedKey(tenant_id, rel_path) catch return false;
        defer key.deinit();
        if (prev := _.files.getPtr(key.asSlice())) {
            prev.deinit();
        }
        return _.files.remove(key.asSlice());
    }

    pub fn fileCount(): usize {
        return _.files.count();
    }

    pub fn tenantFileCount(tenant_id: []const u8): usize {
        if (!isValidTenantId(tenant_id)) return 0;
        let count: usize = 0;
        const slots = _.files.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (!_.files.isOccupied(s)) continue;
            const k = _.files.keyAt(s);
            if (k.len > tenant_id.len && std.mem.startsWith(u8, k, tenant_id) && k[tenant_id.len] == '\n') {
                count += 1;
            }
        }
        return count;
    }

    pub fn listTenantFiles(alloc: std.mem.Allocator, tenant_id: []const u8): ManagedVec<OwnedBytes> ! CapPageError {
        let out = ManagedVec<OwnedBytes>.init(alloc);
        errdefer {
            let i: usize = 0;
            while (i < out.length()) : (i += 1) {
                if (item := out.atMut(i)) item.deinit();
            }
            out.deinit();
        }
        if (!isValidTenantId(tenant_id)) return CapPageError.InvalidArgument;

        const slots = _.files.slotCount();
        let s: usize = 0;
        while (s < slots) : (s += 1) {
            if (!_.files.isOccupied(s)) continue;
            const k = _.files.keyAt(s);
            if (k.len > tenant_id.len + 1 && std.mem.startsWith(u8, k, tenant_id) && k[tenant_id.len] == '\n') {
                let rel = OwnedBytes.fromSlice(alloc, k[tenant_id.len + 1 ..]) catch return CapPageError.OutOfMemory;
                out.push(move rel) catch return CapPageError.OutOfMemory;
            }
        }
        return out;
    }
}

// ============================================================================
// 3. Specs & Result Types
// ============================================================================

pub enum CardLevel {
    L1Json,
    L2Code,
}

pub struct CardSpec {
    pub id: []const u8,
    pub title: []const u8,
    pub level: CardLevel = CardLevel.L2Code,
    pub expandable: bool = true,
}

pub struct PageSpec {
    pub id: []const u8,
    pub title: []const u8,
    pub route: []const u8 = "/",
    pub embedded_card_id: []const u8 = "",
}

pub struct AppComposeSpec {
    pub app_id: []const u8,
    pub app_name: []const u8,
    pub theme_color: []const u8 = "#2563eb",
    pub page_ids: []const []const u8 = &.{},
    pub card_ids: []const []const u8 = &.{},
}

pub struct CheckReport {
    pub passed: bool = true,
    pub error_count: usize = 0,
    pub warning_count: usize = 0,
    pub summary: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): CheckReport {
        return CheckReport {
            passed: true,
            error_count: 0,
            warning_count: 0,
            summary: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.summary.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn summarySlice(): []const u8 {
        return _.summary.asSlice();
    }

    fn addError(*_, msg: []const u8) {
        _.passed = false;
        _.error_count += 1;
        _.summary.appendSlice("ERROR: ") catch {};
        _.summary.appendSlice(msg) catch {};
        _.summary.appendByte('\n') catch {};
    }

    fn addWarning(*_, msg: []const u8) {
        _.warning_count += 1;
        _.summary.appendSlice("WARN: ") catch {};
        _.summary.appendSlice(msg) catch {};
        _.summary.appendByte('\n') catch {};
    }
}

pub struct PwaPublishResult {
    pub app_url: OwnedBytes,
    pub store_package: OwnedBytes,
    pub files_emitted: usize = 0,
    pub manifest_json: OwnedBytes,
    pub active: bool = true,

    pub static fn init(alloc: std.mem.Allocator): PwaPublishResult {
        return PwaPublishResult {
            app_url: OwnedBytes.init(alloc),
            store_package: OwnedBytes.init(alloc),
            files_emitted: 0,
            manifest_json: OwnedBytes.init(alloc),
            active: true,
        };
    }

    ~init() {
        if (_.active) {
            _.app_url.deinit();
            _.store_package.deinit();
            _.manifest_json.deinit();
            _.active = false;
        }
    }

    pub fn deinit(*_) {
        _.~init();
    }

    pub fn appUrlSlice(): []const u8 {
        return _.app_url.asSlice();
    }

    pub fn storePackageSlice(): []const u8 {
        return _.store_package.asSlice();
    }

    pub fn manifestJsonSlice(): []const u8 {
        return _.manifest_json.asSlice();
    }
}

// ============================================================================
// 4. CapPage Builder Tools (Scaffold, Check, Compose, Preview, Publish PWA)
// ============================================================================

/// 1. `scaffoldCard`: Generates a CapPage L1 JSON Card or L2 ESM Code Card + scoped CSS
///    into `cards/<id>/` inside the tenant's isolated workspace.
pub fn scaffoldCard(
    alloc: std.mem.Allocator,
    ws: *CapPageWorkspace,
    tenant_id: []const u8,
    spec: CardSpec,
    now_ms: i64,
): OwnedBytes ! CapPageError {
    if (!isValidArtifactId(spec.id) || spec.title.len == 0) {
        return CapPageError.InvalidArtifactId;
    }

    let entry_path = OwnedBytes.init(alloc);
    errdefer entry_path.deinit();

    if (spec.level == CardLevel.L1Json) {
        entry_path.appendFmt("cards/{s}/card.json", .{spec.id}) catch return CapPageError.OutOfMemory;

        let json = OwnedBytes.init(alloc);
        defer json.deinit();
        json.appendFmt(
            "{{\n  \"id\": \"{s}\",\n  \"title\": \"{s}\",\n  \"expandable\": {s},\n  \"body\": [\n    {{ \"type\": \"header\", \"title\": \"{s}\", \"subtitle\": \"CapPage L1 Card\" }},\n    {{ \"type\": \"metric\", \"label\": \"Status\", \"value\": \"Ready\" }}\n  ],\n  \"actions\": {{\n    \"refresh\": {{ \"description\": \"Refresh card state\", \"confirm\": \"auto\", \"input\": {{}} }}\n  }}\n}}\n",
            .{ spec.id, spec.title, if (spec.expandable) "true" else "false", spec.title },
        ) catch return CapPageError.OutOfMemory;

        ws.seedFile(tenant_id, entry_path.asSlice(), json.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
        return entry_path;
    }

    // L2 ESM Code Card + Scoped CSS
    entry_path.appendFmt("cards/{s}/index.js", .{spec.id}) catch return CapPageError.OutOfMemory;

    let js = OwnedBytes.init(alloc);
    defer js.deinit();
    js.appendFmt(
        "import {{ defineCard }} from '@cappage/card';\n" ++
        "import {{ html }} from '@cappage/core';\n\n" ++
        "export default defineCard({{\n" ++
        "  meta: {{ id: '{s}', title: '{s}', expandable: {s} }},\n" ++
        "  defaultProps: {{ count: 0 }},\n" ++
        "  setup({{ props, signal }}) {{\n" ++
        "    const count = signal(props.count ?? 0);\n" ++
        "    return {{ count }};\n" ++
        "  }},\n" ++
        "  actions: {{\n" ++
        "    increment: {{\n" ++
        "      description: 'Increment counter',\n" ++
        "      input: {{}},\n" ++
        "      run({{ state }}) {{ state.count.value += 1; return {{ count: state.count.value }}; }}\n" ++
        "    }}\n" ++
        "  }},\n" ++
        "  render: ({{ state, actions }}) => html`\n" ++
        "    <section data-cap-card=\"{s}\" class=\"cap-card\">\n" ++
        "      <h3>{s}</h3>\n" ++
        "      <button onClick=${{() => actions.increment({{}})}}>Count: ${{state.count}}</button>\n" ++
        "    </section>\n" ++
        "  `\n" ++
        "}});\n",
        .{ spec.id, spec.title, if (spec.expandable) "true" else "false", spec.id, spec.title },
    ) catch return CapPageError.OutOfMemory;

    let css_path = OwnedBytes.init(alloc);
    defer css_path.deinit();
    css_path.appendFmt("cards/{s}/style.css", .{spec.id}) catch return CapPageError.OutOfMemory;

    let css = OwnedBytes.init(alloc);
    defer css.deinit();
    css.appendFmt(
        "[data-cap-card=\"{s}\"] {{\n" ++
        "  background: var(--cap-bg, #ffffff);\n" ++
        "  color: var(--cap-text, #111827);\n" ++
        "  border-radius: var(--cap-radius, 12px);\n" ++
        "  padding: 16px;\n" ++
        "}}\n",
        .{spec.id},
    ) catch return CapPageError.OutOfMemory;

    ws.seedFile(tenant_id, entry_path.asSlice(), js.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    ws.seedFile(tenant_id, css_path.asSlice(), css.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    return entry_path;
}

/// 2. `scaffoldPage`: Generates a routeable CapPage Page unit (`pages/<id>/index.js` + `style.css`).
pub fn scaffoldPage(
    alloc: std.mem.Allocator,
    ws: *CapPageWorkspace,
    tenant_id: []const u8,
    spec: PageSpec,
    now_ms: i64,
): OwnedBytes ! CapPageError {
    if (!isValidArtifactId(spec.id) || spec.title.len == 0 || spec.route.len == 0 || spec.route[0] != '/') {
        return CapPageError.InvalidArgument;
    }

    let entry_path = OwnedBytes.init(alloc);
    errdefer entry_path.deinit();
    entry_path.appendFmt("pages/{s}/index.js", .{spec.id}) catch return CapPageError.OutOfMemory;

    let js = OwnedBytes.init(alloc);
    defer js.deinit();
    js.appendFmt(
        "import {{ definePage, html }} from '@cappage/core';\n\n" ++
        "export default definePage({{\n" ++
        "  meta: {{ id: '{s}', title: '{s}', route: '{s}' }},\n" ++
        "  deps: [{s}],\n" ++
        "  setup({{ signal }}) {{\n" ++
        "    const ready = signal(true);\n" ++
        "    return {{ ready }};\n" ++
        "  }},\n" ++
        "  render: ({{ state }}) => html`\n" ++
        "    <main data-cap-page=\"{s}\" class=\"cap-page\">\n" ++
        "      <h1>{s}</h1>\n" ++
        "      <p>Ready: ${{state.ready}}</p>\n" ++
        "    </main>\n" ++
        "  `\n" ++
        "}});\n",
        .{
            spec.id,
            spec.title,
            spec.route,
            if (spec.embedded_card_id.len > 0) "'@cappage/card'" else "",
            spec.id,
            spec.title,
        },
    ) catch return CapPageError.OutOfMemory;

    let css_path = OwnedBytes.init(alloc);
    defer css_path.deinit();
    css_path.appendFmt("pages/{s}/style.css", .{spec.id}) catch return CapPageError.OutOfMemory;

    let css = OwnedBytes.init(alloc);
    defer css.deinit();
    css.appendFmt(
        "[data-cap-page=\"{s}\"] {{\n" ++
        "  min-height: 100vh;\n" ++
        "  background: var(--cap-bg, #f9fafb);\n" ++
        "  color: var(--cap-text, #111827);\n" ++
        "}}\n",
        .{spec.id},
    ) catch return CapPageError.OutOfMemory;

    ws.seedFile(tenant_id, entry_path.asSlice(), js.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    ws.seedFile(tenant_id, css_path.asSlice(), css.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    return entry_path;
}

/// Audits raw CapPage Card or Page source strings directly without requiring a workspace lookup.
pub fn checkCapPageSource(
    alloc: std.mem.Allocator,
    kind: ArtifactKind,
    artifact_id: []const u8,
    entry_src: []const u8,
    css_src: ([]const u8)?,
    is_l1_json: bool,
): CheckReport {
    let report = CheckReport.init(alloc);
    if (!isValidArtifactId(artifact_id)) {
        report.addError("invalid artifact id format (expected 3..64 lowercase [a-z0-9-_])");
        return report;
    }

    if (kind == ArtifactKind.Card && is_l1_json) {
        if (!containsSub(entry_src, "\"body\"")) {
            report.addError("L1 JSON card missing required 'body' array");
        }
        return report;
    }

    if (kind == ArtifactKind.Card && !containsSub(entry_src, "defineCard(")) {
        report.addError("L2 Card must export defineCard(...)");
    }
    if (kind == ArtifactKind.Page && !containsSub(entry_src, "definePage(")) {
        report.addError("Page must export definePage(...)");
    }

    // Forbidden globals (CapPage CardHost sandbox contract)
    if (containsSub(entry_src, "window.")) report.addError("forbidden global access: window.*");
    if (containsSub(entry_src, "document.cookie")) report.addError("forbidden global access: document.cookie");
    if (containsSub(entry_src, "localStorage")) report.addError("forbidden global access: localStorage");
    if (containsSub(entry_src, "eval(")) report.addError("forbidden dynamic execution: eval()");
    if (containsSub(entry_src, "new Function")) report.addError("forbidden dynamic execution: new Function");
    if (containsSub(entry_src, "import(")) report.addError("forbidden dynamic import: import()");

    if (css := css_src) {
        let scope_attr = OwnedBytes.init(alloc);
        defer scope_attr.deinit();
        const attr_name = if (kind == ArtifactKind.Card) "data-cap-card" else "data-cap-page";
        scope_attr.appendFmt("[{s}=\"{s}\"]", .{ attr_name, artifact_id }) catch {};
        if (!containsSub(css, scope_attr.asSlice())) {
            report.addError("style.css missing required scoped attribute selector for CSS isolation");
        }
    } else {
        report.addWarning("optional style.css not found; relying on host tokens only");
    }

    return report;
}

/// 3. `checkCapPageArtifact`: Static contract & sandbox audit for Card / Page artifacts in `ws`.
pub fn checkCapPageArtifact(
    alloc: std.mem.Allocator,
    ws: *CapPageWorkspace,
    tenant_id: []const u8,
    kind: ArtifactKind,
    artifact_id: []const u8,
): CheckReport {
    if (!isValidArtifactId(artifact_id)) {
        let report = CheckReport.init(alloc);
        report.addError("invalid artifact id format (expected 3..64 lowercase [a-z0-9-_])");
        return report;
    }

    const dir = if (kind == ArtifactKind.Card) "cards" else "pages";
    let js_path = OwnedBytes.init(alloc);
    defer js_path.deinit();
    js_path.appendFmt("{s}/{s}/index.js", .{ dir, artifact_id }) catch {
        let report = CheckReport.init(alloc);
        report.addError("out of memory while building artifact path");
        return report;
    };

    const js_opt = ws.readFile(tenant_id, js_path.asSlice());
    if (js_opt == null) {
        if (kind == ArtifactKind.Card) {
            let json_path = OwnedBytes.init(alloc);
            defer json_path.deinit();
            json_path.appendFmt("cards/{s}/card.json", .{artifact_id}) catch {
                let report = CheckReport.init(alloc);
                report.addError("out of memory while building L1 card path");
                return report;
            };
            if (json_src := ws.readFile(tenant_id, json_path.asSlice())) {
                return checkCapPageSource(alloc, kind, artifact_id, json_src, null, true);
            }
        }
        let report = CheckReport.init(alloc);
        report.addError("artifact entry file not found in workspace");
        return report;
    }

    let css_path = OwnedBytes.init(alloc);
    defer css_path.deinit();
    css_path.appendFmt("{s}/{s}/style.css", .{ dir, artifact_id }) catch {};
    const css_opt = if (css_path.length() > 0) ws.readFile(tenant_id, css_path.asSlice()) else null;

    return checkCapPageSource(alloc, kind, artifact_id, js_opt.?, css_opt, false);
}

/// 4. `composeApp`: Assembles Cards and Pages into `app.manifest.json` + `src/app.js` router.
pub fn composeApp(
    alloc: std.mem.Allocator,
    ws: *CapPageWorkspace,
    tenant_id: []const u8,
    spec: AppComposeSpec,
    now_ms: i64,
): OwnedBytes ! CapPageError {
    if (!isValidArtifactId(spec.app_id) || spec.app_name.len == 0) {
        return CapPageError.InvalidArtifactId;
    }

    let manifest = OwnedBytes.init(alloc);
    errdefer manifest.deinit();

    manifest.appendFmt(
        "{{\n  \"app_id\": \"{s}\",\n  \"name\": \"{s}\",\n  \"framework\": \"cappage\",\n  \"zero_vdom\": true,\n  \"theme_color\": \"{s}\",\n  \"pages\": [",
        .{ spec.app_id, spec.app_name, spec.theme_color },
    ) catch return CapPageError.OutOfMemory;

    let pi: usize = 0;
    while (pi < spec.page_ids.len) : (pi += 1) {
        if (pi > 0) manifest.appendSlice(", ") catch return CapPageError.OutOfMemory;
        manifest.appendFmt("\"{s}\"", .{spec.page_ids[pi]}) catch return CapPageError.OutOfMemory;
    }
    manifest.appendSlice("],\n  \"cards\": [") catch return CapPageError.OutOfMemory;

    let ci: usize = 0;
    while (ci < spec.card_ids.len) : (ci += 1) {
        if (ci > 0) manifest.appendSlice(", ") catch return CapPageError.OutOfMemory;
        manifest.appendFmt("\"{s}\"", .{spec.card_ids[ci]}) catch return CapPageError.OutOfMemory;
    }
    manifest.appendSlice("]\n}\n") catch return CapPageError.OutOfMemory;

    ws.seedFile(tenant_id, "app.manifest.json", manifest.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;

    let app_js = OwnedBytes.init(alloc);
    defer app_js.deinit();
    app_js.appendFmt(
        "import {{ createApp }} from '@cappage/core';\n" ++
        "import {{ createRouter }} from '@cappage/router';\n\n" ++
        "export const app = createApp({{ id: '{s}', name: '{s}', router: createRouter({{ manifest: './app.manifest.json' }}) }});\n",
        .{ spec.app_id, spec.app_name },
    ) catch return CapPageError.OutOfMemory;

    ws.seedFile(tenant_id, "src/app.js", app_js.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    return manifest;
}

/// 5. `buildPreviewBundle`: Emits a zero-build ESM hot-swap delta manifest JSON for <100ms browser reload.
pub fn buildPreviewBundle(
    alloc: std.mem.Allocator,
    session_id: []const u8,
    preview_rev: u64,
    changed_modules: []const []const u8,
): OwnedBytes ! CapPageError {
    if (session_id.len == 0) {
        return CapPageError.InvalidArgument;
    }
    let out = OwnedBytes.init(alloc);
    errdefer out.deinit();

    out.appendFmt(
        "{{\"session_id\":\"{s}\",\"preview_rev\":{d},\"mode\":\"zero_build_esm\",\"modules\":[",
        .{ session_id, preview_rev },
    ) catch return CapPageError.OutOfMemory;

    let i: usize = 0;
    while (i < changed_modules.len) : (i += 1) {
        if (i > 0) out.appendByte(',') catch return CapPageError.OutOfMemory;
        out.appendFmt("\"/v1/sessions/{s}/preview/{s}?rev={d}\"", .{ session_id, changed_modules[i], preview_rev }) catch return CapPageError.OutOfMemory;
    }
    out.appendSlice("]}") catch return CapPageError.OutOfMemory;
    return out;
}

/// 6. `publishPwa`: Emits installable desktop/mobile SPA/PWA artifacts (`public/manifest.json`,
///    `public/sw.js`, `public/index.html`, `capdux-store.json`) targeting `https://<user>.capdux.app/<app_id>`
///    and `capdux.org` Page Store package coordinates.
pub fn publishPwa(
    alloc: std.mem.Allocator,
    ws: *CapPageWorkspace,
    tenant_id: []const u8,
    username: []const u8,
    spec: AppComposeSpec,
    now_ms: i64,
): PwaPublishResult ! CapPageError {
    if (!isValidArtifactId(spec.app_id) || !isValidArtifactId(username)) {
        return CapPageError.InvalidArtifactId;
    }

    let res = PwaPublishResult.init(alloc);
    errdefer res.deinit();

    res.app_url.appendFmt("https://{s}.capdux.app/{s}", .{ username, spec.app_id }) catch return CapPageError.OutOfMemory;
    res.store_package.appendFmt("@{s}/{s}", .{ username, spec.app_id }) catch return CapPageError.OutOfMemory;

    res.manifest_json.appendFmt(
        "{{\n" ++
        "  \"name\": \"{s}\",\n" ++
        "  \"short_name\": \"{s}\",\n" ++
        "  \"start_url\": \"/{s}/\",\n" ++
        "  \"display\": \"standalone\",\n" ++
        "  \"background_color\": \"#ffffff\",\n" ++
        "  \"theme_color\": \"{s}\",\n" ++
        "  \"icons\": [{{ \"src\": \"/icons/icon-192.png\", \"sizes\": \"192x192\", \"type\": \"image/png\" }}]\n" ++
        "}}\n",
        .{ spec.app_name, spec.app_id, spec.app_id, spec.theme_color },
    ) catch return CapPageError.OutOfMemory;

    let sw = OwnedBytes.init(alloc);
    defer sw.deinit();
    sw.appendFmt(
        "const CACHE = 'cappage-{s}-v1';\n" ++
        "const ASSETS = ['./', './index.html', './manifest.json', '../app.manifest.json', '../src/app.js'];\n" ++
        "self.addEventListener('install', (e) => e.waitUntil(caches.open(CACHE).then((c) => c.addAll(ASSETS))));\n" ++
        "self.addEventListener('fetch', (e) => e.respondWith(caches.match(e.request).then((r) => r || fetch(e.request))));\n",
        .{spec.app_id},
    ) catch return CapPageError.OutOfMemory;

    let html_buf = OwnedBytes.init(alloc);
    defer html_buf.deinit();
    html_buf.appendFmt(
        "<!doctype html>\n<html lang=\"en\">\n<head>\n" ++
        "  <meta charset=\"utf-8\">\n" ++
        "  <meta name=\"viewport\" content=\"width=device-width,initial-scale=1\">\n" ++
        "  <title>{s}</title>\n" ++
        "  <link rel=\"manifest\" href=\"./manifest.json\">\n" ++
        "  <meta name=\"theme-color\" content=\"{s}\">\n" ++
        "</head>\n<body>\n" ++
        "  <div id=\"app\"></div>\n" ++
        "  <script type=\"module\" src=\"../src/app.js\"></script>\n" ++
        "  <script>if ('serviceWorker' in navigator) navigator.serviceWorker.register('./sw.js');</script>\n" ++
        "</body>\n</html>\n",
        .{ spec.app_name, spec.theme_color },
    ) catch return CapPageError.OutOfMemory;

    let store_json = OwnedBytes.init(alloc);
    defer store_json.deinit();
    store_json.appendFmt(
        "{{\"registry\":\"https://capdux.org\",\"package\":\"{s}\",\"hosting_url\":\"{s}\",\"kind\":\"{s}\",\"pwa\":true}}\n",
        .{ res.store_package.asSlice(), res.app_url.asSlice(), artifactKindName(ArtifactKind.App) },
    ) catch return CapPageError.OutOfMemory;

    ws.seedFile(tenant_id, "public/manifest.json", res.manifest_json.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    ws.seedFile(tenant_id, "public/sw.js", sw.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    ws.seedFile(tenant_id, "public/index.html", html_buf.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;
    ws.seedFile(tenant_id, "capdux-store.json", store_json.asSlice(), now_ms) catch return CapPageError.WorkspaceWriteFailed;

    res.files_emitted = 4;
    return res;
}
