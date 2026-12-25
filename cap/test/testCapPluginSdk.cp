// Source: Absorbed from _ref/opencode/packages/plugin/src/** @ f31f18c8 | Synced: 2026-12-26
// CapCode 1:1 OpenCode Plugin SDK Test Suite (Strict-RAII, 0B leak).

const std = @import("std");
import { test, expect_eq } from "cap:test";
import { ManagedVec } from "cap:col";
import {
    AppInfo,
    PluginSdkError,
    PluginRuntimeMode,
    GuiEntrypointFormat,
    PluginDefineInput,
    definePlugin,
    classifyGuiEntrypoint,
    resolvePackageId,
    isLocalSourceSpec,
    isForeignRuntimeModule,
    SchemaFieldType,
    ToolArgEntry,
    ToolSchemaBuilder,
    ToolDescriptor,
    HookName,
    HookDomain,
    IntegrationMethodKind,
    OAuthAuthMode,
    ArtifactVisibility,
    PanelPresentation,
    PluginSdkRegistry,
    CAP_TOOL,
    CAP_HOOK,
    CAP_AUTH,
    CAP_INTEGRATION,
    CAP_PROVIDER,
    CAP_MODEL,
    CAP_VCS,
    CAP_ARTIFACT,
    CAP_WEBSEARCH,
    CAP_WORKTREE,
    CAP_COMMAND,
    CAP_RPC,
    CAP_TUI,
    CAP_GUI,
    ARTIFACT_CAP_STATIC,
    ARTIFACT_CAP_SERVER,
    ARTIFACT_CAP_LIVE_READ,
    makeIntegrationDescriptor,
    makeProviderDescriptor,
    makeVcsDescriptor,
    makeArtifactDescriptor,
    makeWebSearchDescriptor,
    makeWorktreeDescriptor,
    makeCommandDescriptor,
    makeRpcMethodDescriptor,
    makeGuiSlotDescriptor,
} from "../../packages/@cap/plugin-sdk/src/index.cp";

type IndexVec = ManagedVec<usize>;

fn hasSubstr(haystack: []const u8, needle: []const u8): bool {
    if (needle.len == 0) return true;
    if (needle.len > haystack.len) return false;
    let i: usize = 0;
    const limit = haystack.len - needle.len;
    while (i <= limit) : (i += 1) {
        if (std.mem.eql(u8, haystack[i..i + needle.len], needle)) return true;
    }
    return false;
}

fn main() {
    test("1. plugin-sdk: define metadata, GUI classifier, packageID, local source & foreign module guard", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const def = definePlugin(PluginDefineInput {
                id: "capcode.cloudflare",
                name: "Cloudflare Adapter",
                version: "1.4.2",
                description: "Publishes CapPage artifacts and workers",
                runtime_mode: PluginRuntimeMode.Effect,
                priority: 25,
                server_entry: "./dist/server.js",
                tui_entry: "./dist/tui.js",
                rpc_entry: "./dist/rpc.js",
                gui_entry: "/plugins/cf/plugin.toml",
            }) catch unreachable;

            expect_eq(std.mem.eql(u8, def.idSlice(), "capcode.cloudflare"), true);
            expect_eq(std.mem.eql(u8, def.nameSlice(), "Cloudflare Adapter"), true);
            expect_eq(std.mem.eql(u8, def.versionSlice(), "1.4.2"), true);
            expect_eq(def.digestSlice().len, 64);
            expect_eq(def.entrypoints.gui_format == GuiEntrypointFormat.Psychoscript, true);
            expect_eq(std.mem.eql(u8, def.entrypoints.serverSlice(), "./dist/server.js"), true);

            // GUI entrypoint classification
            expect_eq(classifyGuiEntrypoint("/a/b/plugin.toml") == GuiEntrypointFormat.Psychoscript, true);
            expect_eq(classifyGuiEntrypoint("/a/b/gui-experimental.cjs") == GuiEntrypointFormat.LegacyCjs, true);
            expect_eq(classifyGuiEntrypoint("/a/b/gui-experimental.js") == GuiEntrypointFormat.LegacyCjs, true);
            expect_eq(classifyGuiEntrypoint("/a/b/readme.md") == GuiEntrypointFormat.None, true);

            // Invalid GUI entrypoint rejected by definePlugin
            let bad_gui_rejected = false;
            * = definePlugin(PluginDefineInput {
                id: "bad.gui",
                version: "0.1.0",
                gui_entry: "/a/b/invalid.wasm",
            }) catch |e| {
                if (e == PluginSdkError.UnsupportedGuiFormat) bad_gui_rejected = true;
            };
            expect_eq(bad_gui_rejected, true);

            // Fallback packageID & localSource
            expect_eq(std.mem.eql(u8, resolvePackageId("/opt/plugins/my-ext", ""), "my-ext"), true);
            expect_eq(std.mem.eql(u8, resolvePackageId("/opt/plugins/my-ext", "@cap/ext"), "@cap/ext"), true);
            expect_eq(isLocalSourceSpec("./plugins/a"), true);
            expect_eq(isLocalSourceSpec("file:///tmp/plugin"), true);
            expect_eq(isLocalSourceSpec("@opencode/plugin-git"), false);

            // Foreign runtime module guard
            expect_eq(isForeignRuntimeModule("/tmp/ext/node_modules/@opencode/plugin/index.js", "/opt/host"), true);
            expect_eq(isForeignRuntimeModule("/tmp/ext/node_modules/effect/Effect.js", "/opt/host"), true);
            expect_eq(isForeignRuntimeModule("/opt/host/node_modules/effect/Effect.js", "/opt/host"), false);
            expect_eq(isForeignRuntimeModule("/tmp/ext/node_modules/zod/index.js", "/opt/host"), false);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("2. plugin-sdk: tool parameter schema builder, JSON schema output & argument validation", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let sb = ToolSchemaBuilder.init(alloc);
            defer sb.deinit();

            sb.addString("path", "Workspace relative file path", true, 1, 128) catch unreachable;
            sb.addInt("limit", "Max results", false, 1, 500, true) catch unreachable;
            sb.addBool("recursive", "Recurse subdirectories", false, "true") catch unreachable;
            sb.addEnum("mode", "Search mode", true, "exact, regex, fuzzy") catch unreachable;
            sb.addStructured("filters", "Extra filters", SchemaFieldType.Object, false) catch unreachable;
            sb.addStructured("tags", "Tag list", SchemaFieldType.Array, false) catch unreachable;
            expect_eq(sb.fieldCount(), 6);

            // Valid argument set
            const valid_args: [6]ToolArgEntry = [
                ToolArgEntry { name: "path", value: "src/main.cp", value_type: SchemaFieldType.String },
                ToolArgEntry { name: "limit", value: "42", value_type: SchemaFieldType.Integer },
                ToolArgEntry { name: "recursive", value: "true", value_type: SchemaFieldType.Boolean },
                ToolArgEntry { name: "mode", value: "regex", value_type: SchemaFieldType.Enum },
                ToolArgEntry { name: "filters", value: "{\"lang\":\"cp\"}", value_type: SchemaFieldType.Object },
                ToolArgEntry { name: "tags", value: "[\"core\"]", value_type: SchemaFieldType.Array },
            ];
            const r_ok = sb.validateArgs(valid_args[0..]);
            expect_eq(r_ok.ok, true);
            expect_eq(r_ok.issue_count, 0);

            // Missing required + out of bounds + invalid enum
            const bad_args: [2]ToolArgEntry = [
                ToolArgEntry { name: "limit", value: "999", value_type: SchemaFieldType.Integer },
                ToolArgEntry { name: "mode", value: "wildcard", value_type: SchemaFieldType.Enum },
            ];
            const r_bad = sb.validateArgs(bad_args[0..]);
            expect_eq(r_bad.ok, false);
            expect_eq(r_bad.issue_count, 3);
            expect_eq(std.mem.eql(u8, r_bad.errorFieldSlice(), "path"), true);

            // JSON schema generation
            let schema_json = sb.toJsonSchema(alloc) catch unreachable;
            defer schema_json.deinit();
            const js = schema_json.asSlice();
            expect_eq(hasSubstr(js, "\"type\":\"object\""), true);
            expect_eq(hasSubstr(js, "\"enum\":[\"exact\",\"regex\",\"fuzzy\"]"), true);
            expect_eq(hasSubstr(js, "\"minimum\":1,\"maximum\":500"), true);
            expect_eq(hasSubstr(js, "\"required\":[\"path\",\"mode\"]"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("3. plugin-sdk: hook priority ordering, provider scoping, disposal & event subscriptions", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let reg = PluginSdkRegistry.init(alloc, AppInfo { name: "capcode", version: "0.2.0", channel: "beta" });
            defer reg.deinit();

            const p1 = definePlugin(PluginDefineInput { id: "plug.alpha", version: "1.0.0" }) catch unreachable;
            const p2 = definePlugin(PluginDefineInput { id: "plug.beta", version: "1.0.0" }) catch unreachable;
            const p3 = definePlugin(PluginDefineInput { id: "plug.gamma", version: "1.0.0", enabled: false }) catch unreachable;
            reg.registerPlugin(p1) catch unreachable;
            reg.registerPlugin(p2) catch unreachable;
            reg.registerPlugin(p3) catch unreachable;

            // Sandbox registration verified
            expect_eq(reg.sandbox.hasSkill("plug.alpha", "1.0.0"), true);

            // Register hooks out of priority order + provider-scoped hook
            const h_beta = reg.registerHook("plug.beta", HookName.SessionModelRequest, 20, "") catch unreachable;
            const h_alpha_scoped = reg.registerHook("plug.alpha", HookName.SessionModelRequest, 5, "anthropic") catch unreachable;
            const h_alpha_global = reg.registerHook("plug.alpha", HookName.SessionModelRequest, 10, "") catch unreachable;
            * = reg.registerHook("plug.gamma", HookName.SessionModelRequest, 1, "") catch unreachable;

            // Non-model hook rejects provider scope
            let scope_err = false;
            * = reg.registerHook("plug.alpha", HookName.ShellCreateBefore, 10, "openai") catch |e| {
                if (e == PluginSdkError.InvalidArgument) scope_err = true;
            };
            expect_eq(scope_err, true);
            expect_eq(HookName.ShellCreateBefore.domain() == HookDomain.Shell, true);
            expect_eq(HookName.AiSdkLanguage.supportsProviderScope(), true);

            // Resolve for provider="anthropic" -> h_alpha_scoped(5), h_alpha_global(10), h_beta(20) (gamma disabled)
            let ordered = IndexVec.init(alloc);
            defer ordered.deinit();
            reg.resolveOrderedHooks(HookName.SessionModelRequest, "anthropic", &ordered) catch unreachable;
            expect_eq(ordered.len, 3);
            expect_eq(reg.hooks.asSlice()[ordered.asSlice()[0]].registration_id, h_alpha_scoped);
            expect_eq(reg.hooks.asSlice()[ordered.asSlice()[1]].registration_id, h_alpha_global);
            expect_eq(reg.hooks.asSlice()[ordered.asSlice()[2]].registration_id, h_beta);

            // Resolve for provider="openai" -> h_alpha_global(10), h_beta(20)
            reg.resolveOrderedHooks(HookName.SessionModelRequest, "openai", &ordered) catch unreachable;
            expect_eq(ordered.len, 2);
            expect_eq(reg.hooks.asSlice()[ordered.asSlice()[0]].registration_id, h_alpha_global);

            // Dispose h_alpha_global -> only h_beta remains for openai
            expect_eq(reg.disposeHook(h_alpha_global), true);
            expect_eq(reg.disposeHook(h_alpha_global), false);
            reg.resolveOrderedHooks(HookName.SessionModelRequest, "openai", &ordered) catch unreachable;
            expect_eq(ordered.len, 1);
            expect_eq(reg.hooks.asSlice()[ordered.asSlice()[0]].registration_id, h_beta);

            // Event subscriptions: wildcard vs filtered + dispose
            const s_wild = reg.subscribeEvents("plug.alpha", "") catch unreachable;
            const s_filt = reg.subscribeEvents("plug.beta", "session.idle, tool.updated") catch unreachable;
            let matched = IndexVec.init(alloc);
            defer matched.deinit();

            reg.matchEventSubscribers("session.idle", &matched) catch unreachable;
            expect_eq(matched.len, 2);
            reg.matchEventSubscribers("vcs.changed", &matched) catch unreachable;
            expect_eq(matched.len, 1);
            expect_eq(reg.subscriptions.asSlice()[matched.asSlice()[0]].subscription_id, s_wild);

            expect_eq(reg.disposeSubscription(s_filt), true);
            reg.matchEventSubscribers("session.idle", &matched) catch unreachable;
            expect_eq(matched.len, 1);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });

    test("4. plugin-sdk: all domain descriptors, KV storage scan pagination & manifest JSON serialization", () => {
        let gpa = std.heap.DebugAllocator(.{}){};
        {
            const alloc = gpa.allocator();
            let reg = PluginSdkRegistry.init(alloc, AppInfo { name: "capcode", version: "0.3.0", channel: "stable" });
            defer reg.deinit();

            const def = definePlugin(PluginDefineInput {
                id: "capcode.fullstack",
                name: "Fullstack Dux Plugin",
                version: "2.0.0",
                runtime_mode: PluginRuntimeMode.Promise,
                server_entry: "./server.js",
                tui_entry: "./tui.js",
                rpc_entry: "./rpc.js",
                gui_entry: "./gui/plugin.toml",
            }) catch unreachable;
            reg.registerPlugin(def) catch unreachable;

            // Tool with schema
            let td = ToolDescriptor.init(alloc, "capcode.fullstack", "deploy_preview", "cappage", "Deploy preview bundle", true);
            td.schema.addString("target", "Target environment", true, 2, 32) catch unreachable;
            * = reg.registerTool(td) catch unreachable;

            // Hook
            * = reg.registerHook("capcode.fullstack", HookName.ToolExecuteBefore, 10, "") catch unreachable;

            // Auth/Integration, Provider, VCS, Artifact, WebSearch, Worktree, Command, RPC, GUI
            reg.registerIntegration(makeIntegrationDescriptor(
                "capcode.fullstack", "github", "oauth-app", "GitHub OAuth",
                IntegrationMethodKind.OAuth, OAuthAuthMode.Auto, true, true,
            )) catch unreachable;
            reg.registerProvider(makeProviderDescriptor(
                "capcode.fullstack", "cap-llm", "Cap LLM Gateway",
                "https://api.capdux.app/v1", "cap-coder-pro", 12, true, true, true,
            )) catch unreachable;
            reg.registerVcs(makeVcsDescriptor("capcode.fullstack", "jj", "Jujutsu VCS", true, true, true)) catch unreachable;
            reg.registerArtifactProvider(makeArtifactDescriptor(
                "capcode.fullstack", "capdux-pages", "Capdux Pages",
                ARTIFACT_CAP_STATIC | ARTIFACT_CAP_SERVER | ARTIFACT_CAP_LIVE_READ,
                ArtifactVisibility.Public, true, true,
            )) catch unreachable;
            reg.registerWebSearch(makeWebSearchDescriptor("capcode.fullstack", "exa", "Exa Search", true)) catch unreachable;
            reg.registerWorktree(makeWorktreeDescriptor("capcode.fullstack", "git-wt", true, true)) catch unreachable;
            reg.registerCommand(makeCommandDescriptor("capcode.fullstack", "/deploy", "Deploy current CapPage app")) catch unreachable;
            reg.registerRpcMethod(makeRpcMethodDescriptor("capcode.fullstack", "preview", "rebuild", true)) catch unreachable;
            reg.registerGuiSlot(makeGuiSlotDescriptor(
                "capcode.fullstack", "prompt.footer", "preview-page", "preview.toggle",
                PanelPresentation.Panel, GuiEntrypointFormat.Psychoscript,
            )) catch unreachable;

            // Verify auto-promoted capability flags
            const p = reg.plugins.asSlice()[0];
            expect_eq(p.hasCapability(CAP_TOOL), true);
            expect_eq(p.hasCapability(CAP_HOOK), true);
            expect_eq(p.hasCapability(CAP_AUTH | CAP_INTEGRATION), true);
            expect_eq(p.hasCapability(CAP_PROVIDER | CAP_MODEL), true);
            expect_eq(p.hasCapability(CAP_VCS), true);
            expect_eq(p.hasCapability(CAP_ARTIFACT), true);
            expect_eq(p.hasCapability(CAP_WEBSEARCH), true);
            expect_eq(p.hasCapability(CAP_WORKTREE), true);
            expect_eq(p.hasCapability(CAP_COMMAND), true);
            expect_eq(p.hasCapability(CAP_RPC), true);
            expect_eq(p.hasCapability(CAP_GUI), true);
            expect_eq(p.hasCapability(CAP_TUI), false);

            // KV storage CRUD & prefix scan with pagination
            reg.storage.set("plug:a", "{\"n\":1}") catch unreachable;
            reg.storage.set("plug:b", "{\"n\":2}") catch unreachable;
            reg.storage.set("plug:c", "{\"n\":3}") catch unreachable;
            reg.storage.set("other:x", "0") catch unreachable;
            expect_eq(std.mem.eql(u8, reg.storage.get("plug:b").?, "{\"n\":2}"), true);

            let scan_idx = IndexVec.init(alloc);
            defer scan_idx.deinit();
            const more1 = reg.storage.scan("plug:", "", 2, &scan_idx) catch unreachable;
            expect_eq(more1, true);
            expect_eq(scan_idx.len, 2);
            const more2 = reg.storage.scan("plug:", "plug:b", 2, &scan_idx) catch unreachable;
            expect_eq(more2, false);
            expect_eq(scan_idx.len, 1);
            expect_eq(reg.storage.remove("plug:b"), true);
            expect_eq(reg.storage.get("plug:b") == null, true);

            // Manifest JSON serialization
            let summary = reg.serializeRegistrySummaryJson(alloc) catch unreachable;
            defer summary.deinit();
            const s = summary.asSlice();
            expect_eq(hasSubstr(s, "\"pluginCount\":1"), true);
            expect_eq(hasSubstr(s, "\"id\":\"capcode.fullstack\""), true);
            expect_eq(hasSubstr(s, "\"guiFormat\":\"psychoscript\""), true);
            expect_eq(hasSubstr(s, "\"id\":\"deploy_preview\""), true);
            expect_eq(hasSubstr(s, "\"name\":\"tool.execute.before\""), true);
            expect_eq(hasSubstr(s, "\"integrations\":1,\"providers\":1,\"vcs\":1,\"artifacts\":1,\"websearch\":1,\"guiSlots\":1"), true);
        }
        expect_eq(gpa.deinit() == .ok, true);
    });
}
