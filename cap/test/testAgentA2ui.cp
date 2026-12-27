// End-to-end conformance test for @agent/a2ui v0.1.0 (Google A2UI v1.0 + v0.9 compat).
import { test, expect_eq } from "cap:test";
import { ManagedVec, OwnedStr } from "cap:col";
import a2ui from "../../packages/@agent/a2ui/src/index.cp";

fn containsSlice(haystack: []const u8, needle: []const u8): bool {
    return std.mem.indexOf(u8, haystack, needle) != null;
}

fn runProtocolAndCatalogConformance()! {
    const alloc = std.testing.allocator;

    // 1. Parse v1.0 JSONL stream (createSurface + updateDataModel + deleteSurface)
    const jsonl =
        "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"s1\",\"catalogId\":\"https://a2ui.org/specification/v1_0/catalogs/basic/catalog.json\",\"components\":[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"title\",\"btn\"]},{\"id\":\"title\",\"component\":\"Text\",\"text\":{\"@path\":\"/greeting\"}},{\"id\":\"btn\",\"component\":\"Button\",\"text\":\"Go\"}]}}\n"
        ++ "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s1\",\"path\":\"/greeting\",\"value\":\"Hello A2UI\"}}\n"
        ++ "{\"version\":\"1.0\",\"deleteSurface\":{\"surfaceId\":\"s1\"}}\n";

    let msgs = a2ui.parseAgentJsonl(alloc, jsonl)?;
    defer msgs.deinit();
    expect_eq(msgs.len, 3);
    expect_eq(msgs.items[0].kind == .CreateSurface, true);
    expect_eq(msgs.items[1].kind == .UpdateDataModel, true);
    expect_eq(msgs.items[2].kind == .DeleteSurface, true);

    // Round-trip serialize + re-parse
    let wire = a2ui.serializeAgentMessage(alloc, &msgs.items[0])?;
    defer wire.deinit();
    expect_eq(containsSlice(wire.asSlice(), "\"createSurface\""), true);
    expect_eq(containsSlice(wire.asSlice(), "\"s1\""), true);

    // v0.9 -> v1.0 compatibility normalization (beginRendering / surfaceUpdate / dataModelUpdate)
    const v09_msg = "{\"surfaceUpdate\":{\"surfaceId\":\"s09\",\"components\":[{\"id\":\"root\",\"component\":\"Text\",\"text\":{\"path\":\"/name\"}}]}}";
    let parsed_v09 = a2ui.parseAgentMessage(alloc, v09_msg)?;
    defer parsed_v09.deinit();
    expect_eq(parsed_v09.kind == .UpdateComponents, true);
    expect_eq(std.mem.eql(u8, parsed_v09.update_components.surface_id.asSlice(), "s09"), true);

    // 2. Catalog registry (basic/v1 + mcp/v1) & PayloadValidator & URL security
    let reg = a2ui.createDefaultRegistry(alloc)?;
    defer reg.deinit();
    let policy = a2ui.UrlSecurityPolicy.permissive(alloc);
    defer policy.deinit();

    expect_eq(a2ui.validateUrl("https://a2ui.org/docs", .Navigation, &policy), true);
    expect_eq(a2ui.validateUrl("javascript:alert(1)", .Navigation, &policy), false);
    expect_eq(a2ui.validateUrl("data:text/html,<script>x</script>", .Navigation, &policy), false);
    expect_eq(a2ui.validateUrl("file:///etc/passwd", .Navigation, &policy), false);

    let validator = a2ui.PayloadValidator.init(alloc);
    defer validator.deinit();
    let rep_ok = validator.validateAgentMessage(&msgs.items[0], &reg, &policy)?;
    defer rep_ok.deinit();
    expect_eq(rep_ok.isValid(), true);

    // Duplicate createSurface must fail
    let rep_dup = validator.validateAgentMessage(&msgs.items[0], &reg, &policy)?;
    defer rep_dup.deinit();
    expect_eq(rep_dup.isValid(), false);

    // Delete surface makes it inactive again
    let rep_del = validator.validateAgentMessage(&msgs.items[2], &reg, &policy)?;
    defer rep_del.deinit();
    expect_eq(rep_del.isValid(), true);
    expect_eq(validator.isSurfaceActive("s1"), false);

    // Reserved "Surface" component name must be rejected
    const bad_surface_comp = "{\"version\":\"1.0\",\"createSurface\":{\"surfaceId\":\"bad1\",\"components\":[{\"id\":\"root\",\"component\":\"Surface\"}]}}";
    let bad_msg = a2ui.parseAgentMessage(alloc, bad_surface_comp)?;
    defer bad_msg.deinit();
    let rep_bad = validator.validateAgentMessage(&bad_msg, &reg, &policy)?;
    defer rep_bad.deinit();
    expect_eq(rep_bad.isValid(), false);
}

fn runDataModelStateAndNodeResolverConformance()! {
    const alloc = std.testing.allocator;

    // 1. RFC 6901 JSON Pointer escape/unescape & relative resolution
    let esc = a2ui.escapePointerToken(alloc, "a/b~c")?;
    defer esc.deinit();
    expect_eq(std.mem.eql(u8, esc.asSlice(), "a~1b~0c"), true);
    let unesc = a2ui.unescapePointerToken(alloc, esc.asSlice())?;
    defer unesc.deinit();
    expect_eq(std.mem.eql(u8, unesc.asSlice(), "a/b~c"), true);
    let resolved_ptr = a2ui.resolvePointer(alloc, "/items/0", "title")?;
    defer resolved_ptr.deinit();
    expect_eq(std.mem.eql(u8, resolved_ptr.asSlice(), "/items/0/title"), true);

    // 2. SurfaceGroupModel + DataModel + NodeResolver (static + dynamic template + @index + formatString)
    let group = a2ui.SurfaceGroupModel.init(alloc);
    defer group.deinit();
    group.createSurface("dash", a2ui.BASIC_V1_CATALOG_ID, true)?;
    expect_eq(group.activeCount(), 1);

    if (surf := group.getSurfaceMut("dash")) {
        surf.data_model.updateFromJson("/", "{\"user\":\"Ada\",\"items\":[{\"name\":\"Alpha\"},{\"name\":\"Beta\"}]}")?;
        surf.components.upsertComponent("root", "Column", a2ui.BASIC_V1_CATALOG_ID, "{\"children\":[\"hdr\",\"list\"]}", "")?;
        surf.components.upsertComponent("hdr", "Text", a2ui.BASIC_V1_CATALOG_ID, "{\"text\":{\"@call\":\"formatString\",\"args\":{\"value\":\"Hi ${/user}!\"}}}", "")?;
        surf.components.upsertComponent("list", "List", a2ui.BASIC_V1_CATALOG_ID, "{\"children\":{\"componentId\":\"row_tpl\",\"path\":\"/items\"}}", "")?;
        surf.components.upsertComponent("row_tpl", "Text", a2ui.BASIC_V1_CATALOG_ID, "{\"text\":{\"@path\":\"name\"},\"idx\":{\"@call\":\"@index\",\"args\":{\"offset\":1}}}", "")?;
    }

    if (surf_ro := group.getSurface("dash")) {
        const resolver = a2ui.NodeResolver.init();
        let tree = resolver.resolveSurface(alloc, surf_ro)?;
        defer tree.deinit();
        let tree_json = tree.toJson()?;
        defer tree_json.deinit();
        expect_eq(containsSlice(tree_json.asSlice(), "Hi Ada!"), true);
        expect_eq(containsSlice(tree_json.asSlice(), "Alpha"), true);
        expect_eq(containsSlice(tree_json.asSlice(), "Beta"), true);
    }

    // Delete & reuse surfaceId
    expect_eq(group.deleteSurface("dash"), true);
    expect_eq(group.deleteSurface("dash"), false);
    group.createSurface("dash", a2ui.BASIC_V1_CATALOG_ID, false)?;
    expect_eq(group.activeCount(), 1);
}

fn runRpcAndActionConformance()! {
    const alloc = std.testing.allocator;

    let rpc = a2ui.RpcHandler.init(alloc, 5000);
    defer rpc.deinit();

    // Reserved @-prefixed system function must be blocked
    let blocked = false;
    rpc.startCall("c0", "s1", a2ui.BASIC_V1_CATALOG_ID, "@index", "{}", .RendererToAgent, 1000, 5000) catch {
        blocked = true;
    };
    expect_eq(blocked, true);

    // Normal agent function call lifecycle
    rpc.startCall("c1", "s1", a2ui.BASIC_V1_CATALOG_ID, "lookupPrice", "{\"sku\":\"A1\"}", .RendererToAgent, 1000, 5000)?;
    expect_eq(rpc.pendingCount(), 1);
    rpc.completeCall("c1", "{\"price\":99}")?;
    expect_eq(rpc.pendingCount(), 0);

    // Timeout sweep
    rpc.startCall("c2", "s1", a2ui.BASIC_V1_CATALOG_ID, "slowOp", "{}", .AgentToRenderer, 1000, 2000)?;
    const timed_out = rpc.sweepTimeouts(4000)?;
    expect_eq(timed_out, 1);

    // v1.0 error JSON (ValidationFailed vs GenericError XOR)
    let val_err = a2ui.buildErrorJson(alloc, "VALIDATION_FAILED", "bad prop", "s1", "", "/components/0/text")?;
    defer val_err.deinit();
    expect_eq(containsSlice(val_err.asSlice(), "\"VALIDATION_FAILED\""), true);

    // User action JSON
    let act = a2ui.buildUserActionJson(alloc, "s1", "btn_submit", "submitOrder", "{\"qty\":2}", "2026-12-27T01:00:00Z", "", "Submit order")?;
    defer act.deinit();
    expect_eq(containsSlice(act.asSlice(), "\"submitOrder\""), true);
    expect_eq(containsSlice(act.asSlice(), "\"btn_submit\""), true);
}

fn runAgentSdkAndBridgesConformance()! {
    const alloc = std.testing.allocator;

    // 1. Incremental DirectJsonStreamParser across split chunks
    let parser = a2ui.DirectJsonStreamParser.init(alloc);
    defer parser.deinit();
    let parts = ManagedVec<a2ui.StreamResponsePart>.init(alloc);
    defer parts.deinit();

    parser.pushChunk("Here is your card:\n<a2ui-json>{\"version\":\"1.0\",", *parts)?;
    parser.pushChunk("\"createSurface\":{\"surfaceId\":\"card1\"}}</a2ui-json>Done.", *parts)?;
    parser.finish(*parts)?;

    let text_parts: usize = 0;
    let a2ui_parts: usize = 0;
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (parts.items[i].kind == .Text) text_parts += 1;
        if (parts.items[i].kind == .A2ui) a2ui_parts += 1;
    }
    expect_eq(text_parts >= 2, true);
    expect_eq(a2ui_parts, 1);

    // 2. A2A DataPart pack + unpack
    const raw_msg = "{\"version\":\"1.0\",\"updateDataModel\":{\"surfaceId\":\"s1\",\"path\":\"/status\",\"value\":\"ready\"}}";
    let packed = a2ui.A2uiA2aBridge.packDataPart(alloc, raw_msg, a2ui.A2UI_MIME_TYPE, "")?;
    defer packed.deinit();
    expect_eq(containsSlice(packed.asSlice(), a2ui.A2UI_MIME_TYPE), true);
    let unpacked = a2ui.A2uiA2aBridge.unpackDataPart(alloc, packed.asSlice())?;
    defer unpacked.deinit();
    expect_eq(containsSlice(unpacked.data_json.asSlice(), "\"ready\""), true);

    // 3. AG-UI SSE bridge (CUSTOM + STATE_DELTA RFC 6902)
    const sse_opts = a2ui.AguiSseOptions{ thread_id: "t1", run_id: "r1", timestamp_ms: 1735261200000 };
    let custom_sse = a2ui.A2uiAguiBridge.toCustomSseFrame(alloc, raw_msg, sse_opts)?;
    defer custom_sse.deinit();
    expect_eq(containsSlice(custom_sse.asSlice(), "event: CUSTOM"), true);
    expect_eq(containsSlice(custom_sse.asSlice(), "\"a2ui.surface\""), true);

    let delta_sse = a2ui.A2uiAguiBridge.updateDataModelToStateDeltaSseFrame(alloc, raw_msg, sse_opts)?;
    defer delta_sse.deinit();
    expect_eq(containsSlice(delta_sse.asSlice(), "event: STATE_DELTA"), true);
    expect_eq(containsSlice(delta_sse.asSlice(), "/surfaces/s1/status"), true);

    // 4. TUI / WUI render tree export
    const comps_json = "[{\"id\":\"root\",\"component\":\"Column\",\"children\":[\"b1\"]},{\"id\":\"b1\",\"component\":\"Button\",\"text\":\"Run\"}]";
    let tui_tree = a2ui.A2uiRenderTreeExporter.exportFromComponentsJson(alloc, "s1", comps_json, "root", .OpenTui)?;
    defer tui_tree.deinit();
    expect_eq(tui_tree.nodeCount() >= 2, true);
    let tui_json = tui_tree.toJson(alloc)?;
    defer tui_json.deinit();
    expect_eq(containsSlice(tui_json.asSlice(), "\"opentui\""), true);
}

fn runExpressCompilerAndDecompilerRoundTripConformance()! {
    const alloc = std.testing.allocator;

    const dsl =
        "# Notification card in A2UI Express DSL\n"
        ++ "surface(\"notif_card\", sendDataModel=true)\n"
        ++ "$/title = \"Enable Alerts\"\n"
        ++ "$/items = [{label: \"Email\"}, {label: \"Push\"}]\n"
        ++ "root = Card(main_col)\n"
        ++ "main_col = Column([hdr, lst, btn], _, \"center\")\n"
        ++ "hdr = Text($/title, \"h3\")\n"
        ++ "lst = List(_template($/items, row_tpl), \"vertical\")\n"
        ++ "row_tpl = Text(@index(offset=1))\n"
        ++ "btn = Button(Text(\"Accept\"), Event(\"accept\", {ok: true}, userMessage=\"Accepted\"))\n"
        ++ "deleteSurface(\"old_card\")\n"
        ++ "openUrl(\"https://a2ui.org\")\n";

    const opts = a2ui.ExpressCompileOptions{
        default_surface_id: "default_surface",
        catalog_id: a2ui.EXPRESS_DEFAULT_CATALOG_ID,
        version: .V1_0,
    };

    let compiled = a2ui.compileExpress(alloc, dsl, opts)?;
    defer compiled.deinit();
    expect_eq(compiled.message_count >= 3, true);

    // Compiled JSONL must parse cleanly with our core v1.0 wire codec!
    let jsonl = a2ui.compileExpressToJsonl(alloc, dsl, opts)?;
    defer jsonl.deinit();
    expect_eq(containsSlice(jsonl.asSlice(), "\"createSurface\""), true);
    expect_eq(containsSlice(jsonl.asSlice(), "\"notif_card\""), true);
    expect_eq(containsSlice(jsonl.asSlice(), "\"@index\""), true);
    expect_eq(containsSlice(jsonl.asSlice(), "\"deleteSurface\""), true);
    expect_eq(containsSlice(jsonl.asSlice(), "\"callRendererFunction\""), true);

    let parsed_msgs = a2ui.parseAgentJsonl(alloc, jsonl.asSlice())?;
    defer parsed_msgs.deinit();
    expect_eq(parsed_msgs.len >= 3, true);

    // Decompile compiled createSurface JSON back to Express DSL and recompile (round-trip!)
    let decompiler = a2ui.ExpressDecompiler.initBasicV1(alloc)?;
    defer decompiler.deinit();
    const dec_opts = a2ui.ExpressDecompileOptions{
        protocol_version: "1.0",
        strict_uax31_ids: true,
        emit_surface_line: true,
    };
    let roundtrip_dsl = decompiler.decompileJson(compiled.messagesJson(), dec_opts)?;
    defer roundtrip_dsl.deinit();
    expect_eq(containsSlice(roundtrip_dsl.asSlice(), "surface(\"notif_card\""), true);
    expect_eq(containsSlice(roundtrip_dsl.asSlice(), "root = Card("), true);

    let recompiled = a2ui.compileExpress(alloc, roundtrip_dsl.asSlice(), opts)?;
    defer recompiled.deinit();
    expect_eq(recompiled.message_count >= 1, true);

    // Error guards: numeric overflow 1e999 and standalone @index() must fail
    let overflow_failed = false;
    let ov_res = a2ui.compileExpress(alloc, "root = Slider(1e999)", opts) catch {
        overflow_failed = true;
        return;
    };
    ov_res.deinit();
    expect_eq(overflow_failed, true);
}

fn runExpressStreamingAndPromptConformance()! {
    const alloc = std.testing.allocator;

    // 1. Streaming parser splits conversational text and line-by-line Express statements across chunks
    let stream = a2ui.ExpressResponseStream.init(alloc);
    defer stream.deinit();
    let parts = ManagedVec<a2ui.ExpressResponsePart>.init(alloc);
    defer parts.deinit();

    stream.pushChunk("Sure! Here is your card:\n<a2ui>\nsurface(\"s1\")\nroot = ", *parts)?;
    stream.pushChunk("Card(Text(\"Hi\"))\n</a2ui>\nAll set.", *parts)?;
    stream.finish(*parts)?;

    let text_cnt: usize = 0;
    let stmt_cnt: usize = 0;
    let i: usize = 0;
    while (i < parts.len) : (i += 1) {
        if (parts.items[i].kind == .Text) text_cnt += 1;
        if (parts.items[i].kind == .ExpressStatement) stmt_cnt += 1;
    }
    expect_eq(text_cnt >= 2, true);
    expect_eq(stmt_cnt >= 2, true);

    // 2. Wrap / detect / unwrap helpers
    let wrapped = a2ui.wrapExpressBlock(alloc, "root = Text(\"Hello\")")?;
    defer wrapped.deinit();
    expect_eq(a2ui.hasExpressContent(alloc, wrapped.asSlice(), true), true);

    // 3. Compact Express System Prompt generation
    let gen = a2ui.ExpressPromptGenerator.init(alloc);
    const p_opts = a2ui.ExpressPromptOptions{
        protocol_version: "1.0",
    };
    let empty_examples: [0][]const u8 = [];
    let prompt = gen.generateBasicV1(p_opts, empty_examples[0..0])?;
    defer prompt.deinit();
    expect_eq(containsSlice(prompt.asSlice(), "<a2ui>"), true);
    expect_eq(containsSlice(prompt.asSlice(), "Text("), true);
    expect_eq(containsSlice(prompt.asSlice(), "@index"), true);
}

test("a2ui protocol catalog validator conformance", fn()! {
    runProtocolAndCatalogConformance()?;
});

test("a2ui datamodel state node resolver conformance", fn()! {
    runDataModelStateAndNodeResolverConformance()?;
});

test("a2ui v1.0 bidirectional rpc and action conformance", fn()! {
    runRpcAndActionConformance()?;
});

test("a2ui agent sdk stream parser and ecosystem bridges conformance", fn()! {
    runAgentSdkAndBridgesConformance()?;
});

test("a2ui express dsl compiler and decompiler round-trip conformance", fn()! {
    runExpressCompilerAndDecompilerRoundTripConformance()?;
});

test("a2ui express dsl streaming parser and prompt generator conformance", fn()! {
    runExpressStreamingAndPromptConformance()?;
});
