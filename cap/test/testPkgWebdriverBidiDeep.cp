// Source: Comprehensive unit tests for @cap/webdriver-bidi (all 7 W3C domains, codec, RemoteValue, subscriptions & session state machine).

import { test, expect_eq } from "cap:test";
import { JSON } from "cap:json";
import {
    DEFAULT_USER_CONTEXT,
    BidiErrorCode,
    BidiMessageKind,
    BidiCommand,
    BidiDomain,
    BidiProtocolRegistry,
    bidiUserContextFromBrowserContextId,
    bidiUserContextToBrowserContextId,
    jsonStr,
    jsonUint,
    jsonBool,
    jsonEmptyObject,
    JsonObjectBuilder,
    BidiBytesValue,
    parseBytesValue,
    parseBidiCommandJson,
    parseBidiMessageJson,
    encodeCommandJson,
    encodeSuccessResponseJson,
    encodeErrorResponseJson,
    encodeEventJson,
    RemoteValueType,
    BidiRemoteValue,
    encodeRemoteValueFromJson,
    encodeRemoteValue,
    decodeRemoteValue,
    validateLocalOrRemoteArgument,
    normalizeDeepSerializedValue,
    BidiStackFrame,
    BidiStackTrace,
    BidiRealmInfo,
    BrowsingContextInfo,
    buildBrowsingContextCreatedEvent,
    buildBrowsingContextNavigationEvent,
    BidiLogLevel,
    BidiLogSource,
    BidiConsoleLogEntry,
    BidiJavascriptLogEntry,
    buildConsoleLogEntryEvent,
    buildJavascriptLogEntryEvent,
    buildScriptMessageEvent,
    buildScriptRealmCreatedEvent,
    buildScriptRealmDestroyedEvent,
    BidiNetworkRequestData,
    BidiNetworkResponseData,
    buildNetworkEvent,
    PartitionDescriptorKind,
    parsePartitionDescriptor,
    BidiCookie,
    encodeBidiCookie,
    encodePartitionKey,
    BidiFrameIndex,
    BidiSubscriptionManager,
    BidiSessionRegistry,
    BidiDispatchTarget,
    BidiConnectionState,
} from "../../packages/webdriver-bidi/src/index.cp";

fn eqStr(a: []const u8, b: []const u8): bool {
    return std.mem.eql(u8, a, b);
}

fn optStrEq(a: ([]const u8)?, b: []const u8): bool {
    const s = a orelse return false;
    return std.mem.eql(u8, s, b);
}

fn runTest1(): void! {
        const codes: [20]BidiErrorCode = [
            .InvalidArgument,
            .InvalidSelector,
            .InvalidSessionId,
            .NoSuchAlert,
            .NoSuchHandle,
            .NoSuchHistoryEntry,
            .NoSuchNode,
            .NoSuchNetworkCollector,
            .NoSuchNetworkData,
            .NoSuchRequest,
            .NoSuchScript,
            .NoSuchFrame,
            .NoSuchUserContext,
            .SessionNotCreated,
            .UnableToCaptureScreen,
            .UnableToSetFileInput,
            .UnableToSetCookie,
            .UnsupportedOperation,
            .UnknownCommand,
            .UnknownError,
        ];
        for (c of codes) {
            const wire = c.asStr();
            const parsed = BidiErrorCode.fromStr(wire);
            expect_eq(parsed != null, true);
            expect_eq(parsed.? == c, true);
        }
        expect_eq(BidiErrorCode.fromStr("not a real error") == null, true);
        expect_eq(eqStr(bidiUserContextFromBrowserContextId("BID-default"), DEFAULT_USER_CONTEXT), true);
        expect_eq(eqStr(bidiUserContextFromBrowserContextId("BID-42"), DEFAULT_USER_CONTEXT), true);
        expect_eq(eqStr(bidiUserContextFromBrowserContextId("user-ctx-1"), "user-ctx-1"), true);
        expect_eq(bidiUserContextToBrowserContextId("default") == null, true);
        expect_eq(optStrEq(bidiUserContextToBrowserContextId("user-ctx-1"), "user-ctx-1"), true);
}

fn runTest2(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        // Command roundtrip with goog:channel
        const cmd_in = BidiCommand{
            id: 7,
            method: "session.status",
            params: jsonEmptyObject(),
            channel: "chan-alpha",
        };
        const cmd_json = encodeCommandJson(alloc, cmd_in) catch unreachable;
        const parsed_cmd = parseBidiCommandJson(alloc, cmd_json);
        expect_eq(parsed_cmd.ok, true);
        expect_eq(parsed_cmd.command.id, 7 as u64);
        expect_eq(eqStr(parsed_cmd.command.method, "session.status"), true);
        expect_eq(optStrEq(parsed_cmd.command.channel, "chan-alpha"), true);

        // Strict validation failures
        expect_eq(parseBidiCommandJson(alloc, "{not-json").ok, false);
        expect_eq(parseBidiCommandJson(alloc, "{\"id\":-1,\"method\":\"session.status\",\"params\":{}}").ok, false);
        expect_eq(parseBidiCommandJson(alloc, "{\"id\":1.5,\"method\":\"session.status\",\"params\":{}}").ok, false);
        expect_eq(parseBidiCommandJson(alloc, "{\"id\":1,\"method\":\"\",\"params\":{}}").ok, false);
        expect_eq(parseBidiCommandJson(alloc, "{\"id\":1,\"method\":\"session.status\",\"params\":[]}").ok, false);
        expect_eq(parseBidiCommandJson(alloc, "{\"id\":1,\"method\":\"session.status\",\"params\":{},\"goog:channel\":123}").ok, false);

        // SuccessResponse roundtrip
        let res_b = JsonObjectBuilder.init(alloc);
        res_b.putBool("ready", true) catch unreachable;
        const ok_json = encodeSuccessResponseJson(alloc, 42, res_b.build() catch unreachable) catch unreachable;
        const ok_msg = parseBidiMessageJson(alloc, ok_json);
        expect_eq(ok_msg.ok, true);
        expect_eq(ok_msg.message.isSuccess(), true);
        expect_eq(ok_msg.message.response.id, 42 as u64);
        expect_eq(ok_msg.message.response.result.get("ready").?.asBool().?, true);

        // ErrorResponse roundtrip (with id and without id)
        const err_json = encodeErrorResponseJson(alloc, 99, .NoSuchFrame, "frame gone") catch unreachable;
        const err_msg = parseBidiMessageJson(alloc, err_json);
        expect_eq(err_msg.ok, true);
        expect_eq(err_msg.message.isError(), true);
        expect_eq(err_msg.message.error_response.id.?, 99 as u64);
        expect_eq(err_msg.message.error_response.code == .NoSuchFrame, true);
        expect_eq(eqStr(err_msg.message.error_response.message, "frame gone"), true);

        const err_no_id_json = encodeErrorResponseJson(alloc, null, .InvalidArgument, "bad json") catch unreachable;
        const err_no_id = parseBidiMessageJson(alloc, err_no_id_json);
        expect_eq(err_no_id.ok, true);
        expect_eq(err_no_id.message.error_response.id == null, true);

        // Event roundtrip
        let ev_b = JsonObjectBuilder.init(alloc);
        ev_b.putStr("context", "ctx-1") catch unreachable;
        const ev_json = encodeEventJson(alloc, "browsingContext.load", ev_b.build() catch unreachable) catch unreachable;
        const ev_msg = parseBidiMessageJson(alloc, ev_json);
        expect_eq(ev_msg.ok, true);
        expect_eq(ev_msg.message.isEvent(), true);
        expect_eq(eqStr(ev_msg.message.event.method, "browsingContext.load"), true);
        expect_eq(eqStr(ev_msg.message.event.params.get("context").?.asString().?, "ctx-1"), true);
}

fn runTest3(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        let reg = BidiSessionRegistry.init(alloc);
        defer reg.deinit();
        let conn = BidiConnectionState.initWithWebSocketUrl(alloc, "ws://127.0.0.1:9222/session") catch unreachable;
        defer conn.deinit();

        // session.status before session.new => ready: true
        const st1 = conn.handleRawJson("{\"id\":1,\"method\":\"session.status\",\"params\":{}}", *reg) catch unreachable;
        expect_eq(eqStr(st1.response.get("type").?.asString().?, "success"), true);
        expect_eq(st1.response.get("result").?.get("ready").?.asBool().?, true);

        // Session-requiring command before session.new => invalid session id
        const no_sess = conn.handleRawJson("{\"id\":2,\"method\":\"browsingContext.getTree\",\"params\":{}}", *reg) catch unreachable;
        expect_eq(eqStr(no_sess.response.get("type").?.asString().?, "error"), true);
        expect_eq(eqStr(no_sess.response.get("error").?.asString().?, "invalid session id"), true);

        // Duplicate capability in alwaysMatch and firstMatch => invalid argument
        const bad_caps = conn.handleRawJson(
            "{\"id\":3,\"method\":\"session.new\",\"params\":{\"capabilities\":{\"alwaysMatch\":{\"browserName\":\"moli\"},\"firstMatch\":[{\"browserName\":\"moli\"}]}}}",
            *reg,
        ) catch unreachable;
        expect_eq(eqStr(bad_caps.response.get("error").?.asString().?, "invalid argument"), true);

        // Valid session.new with unhandledPromptBehavior
        const new_res = conn.handleRawJson(
            "{\"id\":4,\"method\":\"session.new\",\"params\":{\"capabilities\":{\"alwaysMatch\":{\"unhandledPromptBehavior\":{\"default\":\"accept\",\"confirm\":\"dismiss\"}}}}}",
            *reg,
        ) catch unreachable;
        expect_eq(eqStr(new_res.response.get("type").?.asString().?, "success"), true);
        const sid = new_res.response.get("result").?.get("sessionId").?.asString().?;
        expect_eq(eqStr(sid, "bidi-session-1"), true);
        expect_eq(eqStr(new_res.response.get("result").?.get("capabilities").?.get("webSocketUrl").?.asString().?, "ws://127.0.0.1:9222/session"), true);
        expect_eq(eqStr(conn.unhandled_prompt_behavior.handlerFor("alert"), "accept"), true);
        expect_eq(eqStr(conn.unhandled_prompt_behavior.handlerFor("confirm"), "dismiss"), true);
        expect_eq(reg.activeCount(), 1 as usize);

        // Second session.new => session not created
        const dup = conn.handleRawJson("{\"id\":5,\"method\":\"session.new\",\"params\":{}}", *reg) catch unreachable;
        expect_eq(eqStr(dup.response.get("error").?.asString().?, "session not created"), true);

        // Unknown command => unknown command
        const unk = conn.handleRawJson("{\"id\":6,\"method\":\"foo.bar\",\"params\":{}}", *reg) catch unreachable;
        expect_eq(eqStr(unk.response.get("error").?.asString().?, "unknown command"), true);

        // session.end => closes connection and releases session
        const end_res = conn.handleRawJson("{\"id\":7,\"method\":\"session.end\",\"params\":{}}", *reg) catch unreachable;
        expect_eq(eqStr(end_res.response.get("type").?.asString().?, "success"), true);
        expect_eq(end_res.close_connection, true);
        expect_eq(reg.activeCount(), 0 as usize);
}

fn runTest4(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        let reg = BidiSessionRegistry.init(alloc);
        defer reg.deinit();
        let conn = BidiConnectionState.init(alloc) catch unreachable;
        defer conn.deinit();
        * = conn.handleRawJson("{\"id\":1,\"method\":\"session.new\",\"params\":{}}", *reg) catch unreachable;

        const valid_cmds: [11][]const u8 = [
            "{\"id\":10,\"method\":\"browsingContext.getTree\",\"params\":{\"maxDepth\":2}}",
            "{\"id\":11,\"method\":\"browsingContext.create\",\"params\":{\"type\":\"tab\",\"background\":true}}",
            "{\"id\":12,\"method\":\"browsingContext.navigate\",\"params\":{\"context\":\"ctx-1\",\"url\":\"https://example.com\",\"wait\":\"complete\"}}",
            "{\"id\":13,\"method\":\"browsingContext.reload\",\"params\":{\"context\":\"ctx-1\",\"ignoreCache\":true,\"wait\":\"interactive\"}}",
            "{\"id\":14,\"method\":\"browsingContext.close\",\"params\":{\"context\":\"ctx-1\",\"promptUnload\":false}}",
            "{\"id\":15,\"method\":\"browsingContext.captureScreenshot\",\"params\":{\"context\":\"ctx-1\",\"origin\":\"document\",\"format\":{\"type\":\"image/jpeg\",\"quality\":0.8}}}",
            "{\"id\":16,\"method\":\"browsingContext.print\",\"params\":{\"context\":\"ctx-1\",\"orientation\":\"landscape\",\"scale\":1.25,\"background\":true}}",
            "{\"id\":17,\"method\":\"browsingContext.locateNodes\",\"params\":{\"context\":\"ctx-1\",\"locator\":{\"type\":\"css\",\"value\":\"#app\"},\"maxNodeCount\":5}}",
            "{\"id\":18,\"method\":\"browsingContext.setViewport\",\"params\":{\"context\":\"ctx-1\",\"viewport\":{\"width\":1280,\"height\":720},\"devicePixelRatio\":2}}",
            "{\"id\":19,\"method\":\"browsingContext.activate\",\"params\":{\"context\":\"ctx-1\"}}",
            "{\"id\":20,\"method\":\"browsingContext.traverseHistory\",\"params\":{\"context\":\"ctx-1\",\"delta\":-1}}",
        ];
        for (raw of valid_cmds) {
            const out = conn.handleRawJson(raw, *reg) catch unreachable;
            expect_eq(out.target == .AutomationBackend, true);
            expect_eq(out.domain == .BrowsingContext, true);
        }

        // Invalid wait / scale / locator type rejected with invalid argument
        const bad_nav = conn.handleRawJson("{\"id\":21,\"method\":\"browsingContext.navigate\",\"params\":{\"context\":\"ctx-1\",\"url\":\"https://a.test\",\"wait\":\"bogus\"}}", *reg) catch unreachable;
        expect_eq(bad_nav.target == .Error, true);
        expect_eq(eqStr(bad_nav.response.get("error").?.asString().?, "invalid argument"), true);

        const bad_print = conn.handleRawJson("{\"id\":22,\"method\":\"browsingContext.print\",\"params\":{\"context\":\"ctx-1\",\"scale\":3.5}}", *reg) catch unreachable;
        expect_eq(bad_print.target == .Error, true);

        const bad_loc = conn.handleRawJson("{\"id\":23,\"method\":\"browsingContext.locateNodes\",\"params\":{\"context\":\"ctx-1\",\"locator\":{\"type\":\"bogus\",\"value\":\"x\"}}}", *reg) catch unreachable;
        expect_eq(bad_loc.target == .Error, true);

        // Events: contextCreated & navigationStarted / domContentLoaded / load
        const created = buildBrowsingContextCreatedEvent(alloc, BrowsingContextInfo{
            context: "ctx-1",
            url: "https://example.com",
            original_opener: "ctx-0",
            user_context: "default",
        }) catch unreachable;
        expect_eq(eqStr(created.get("method").?.asString().?, "browsingContext.contextCreated"), true);
        expect_eq(eqStr(created.get("params").?.get("context").?.asString().?, "ctx-1"), true);
        expect_eq(eqStr(created.get("params").?.get("originalOpener").?.asString().?, "ctx-0"), true);

        const nav_ev = buildBrowsingContextNavigationEvent(alloc, "browsingContext.navigationStarted", "ctx-1", "nav-1", "https://example.com", 1700000000000) catch unreachable;
        expect_eq(eqStr(nav_ev.get("method").?.asString().?, "browsingContext.navigationStarted"), true);
        expect_eq(eqStr(nav_ev.get("params").?.get("navigation").?.asString().?, "nav-1"), true);
}

fn runTest5(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        let reg = BidiSessionRegistry.init(alloc);
        defer reg.deinit();
        let conn = BidiConnectionState.init(alloc) catch unreachable;
        defer conn.deinit();
        * = conn.handleRawJson("{\"id\":1,\"method\":\"session.new\",\"params\":{}}", *reg) catch unreachable;

        const valid_cmds: [6][]const u8 = [
            "{\"id\":30,\"method\":\"script.evaluate\",\"params\":{\"expression\":\"1+2\",\"target\":{\"context\":\"ctx-1\",\"sandbox\":\"isolated\"},\"awaitPromise\":true,\"resultOwnership\":\"root\"}}",
            "{\"id\":31,\"method\":\"script.callFunction\",\"params\":{\"functionDeclaration\":\"(a,b)=>a+b\",\"target\":{\"realm\":\"realm-1\"},\"arguments\":[{\"type\":\"number\",\"value\":10},{\"type\":\"number\",\"value\":\"NaN\"},{\"type\":\"bigint\",\"value\":\"-9007199254740993\"},{\"type\":\"regexp\",\"value\":{\"pattern\":\"abc\",\"flags\":\"gi\"}},{\"type\":\"channel\",\"value\":{\"channel\":\"ch1\"}}]}}",
            "{\"id\":32,\"method\":\"script.disown\",\"params\":{\"target\":{\"context\":\"ctx-1\"},\"handles\":[\"h-1\",\"h-2\"]}}",
            "{\"id\":33,\"method\":\"script.addPreloadScript\",\"params\":{\"functionDeclaration\":\"()=>{}\",\"contexts\":[\"ctx-1\"],\"sandbox\":\"s1\"}}",
            "{\"id\":34,\"method\":\"script.removePreloadScript\",\"params\":{\"script\":\"preload-1\"}}",
            "{\"id\":35,\"method\":\"script.getRealms\",\"params\":{\"context\":\"ctx-1\",\"type\":\"window\"}}",
        ];
        for (raw of valid_cmds) {
            const out = conn.handleRawJson(raw, *reg) catch unreachable;
            expect_eq(out.target == .AutomationBackend, true);
            expect_eq(out.domain == .Script, true);
        }

        // Sandbox with realm (forbidden) & invalid bigint LocalValue
        const bad_tgt = conn.handleRawJson("{\"id\":36,\"method\":\"script.evaluate\",\"params\":{\"expression\":\"1\",\"target\":{\"realm\":\"r1\",\"sandbox\":\"sb\"}}}", *reg) catch unreachable;
        expect_eq(bad_tgt.target == .Error, true);

        const bad_bigint = JSON.parse(alloc, "{\"type\":\"bigint\",\"value\":\"12abc\"}") catch unreachable;
        expect_eq(validateLocalOrRemoteArgument(bad_bigint, 0).ok, false);

        // RemoteValue encode & decode roundtrip
        const rv_special = BidiRemoteValue{ kind: .Number, special_number: "-0", handle: "h-0" };
        const rv_wire = encodeRemoteValue(alloc, rv_special) catch unreachable;
        const rv_dec = decodeRemoteValue(rv_wire);
        expect_eq(rv_dec.ok, true);
        expect_eq(rv_dec.value.kind == .Number, true);
        expect_eq(optStrEq(rv_dec.value.special_number, "-0"), true);
        expect_eq(optStrEq(rv_dec.value.handle, "h-0"), true);

        // Recursive JsonValue -> RemoteValue encoding
        const plain = JSON.parse(alloc, "{\"a\":[1,true,\"hi\",null]}") catch unreachable;
        const rv_obj = encodeRemoteValueFromJson(alloc, plain, "h-obj") catch unreachable;
        expect_eq(eqStr(rv_obj.get("type").?.asString().?, "object"), true);
        expect_eq(eqStr(rv_obj.get("handle").?.asString().?, "h-obj"), true);

        // DeepSerializedValue normalization (weakLocalObjectReference -> internalId, platformobject -> object)
        const deep_in = JSON.parse(alloc, "{\"type\":\"platformobject\",\"weakLocalObjectReference\":7}") catch unreachable;
        const deep_out = normalizeDeepSerializedValue(alloc, deep_in) catch unreachable;
        expect_eq(eqStr(deep_out.get("type").?.asString().?, "object"), true);
        expect_eq(eqStr(deep_out.get("internalId").?.asString().?, "7"), true);

        // Script events
        const msg_ev = buildScriptMessageEvent(alloc, "ch1", rv_wire, "realm-1", "ctx-1") catch unreachable;
        expect_eq(eqStr(msg_ev.get("method").?.asString().?, "script.message"), true);
        const rc_ev = buildScriptRealmCreatedEvent(alloc, BidiRealmInfo{ realm: "realm-1", origin: "https://example.com", realm_type: "window", context: "ctx-1" }) catch unreachable;
        expect_eq(eqStr(rc_ev.get("method").?.asString().?, "script.realmCreated"), true);
        const rd_ev = buildScriptRealmDestroyedEvent(alloc, "realm-1") catch unreachable;
        expect_eq(eqStr(rd_ev.get("method").?.asString().?, "script.realmDestroyed"), true);
}

fn runTest6(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        let reg = BidiSessionRegistry.init(alloc);
        defer reg.deinit();
        let conn = BidiConnectionState.init(alloc) catch unreachable;
        defer conn.deinit();
        * = conn.handleRawJson("{\"id\":1,\"method\":\"session.new\",\"params\":{}}", *reg) catch unreachable;

        // Network commands
        const net_cmds: [6][]const u8 = [
            "{\"id\":40,\"method\":\"network.addIntercept\",\"params\":{\"phases\":[\"beforeRequestSent\",\"responseStarted\"],\"urlPatterns\":[{\"type\":\"string\",\"pattern\":\"https://example.com/*\"}]}}",
            "{\"id\":41,\"method\":\"network.removeIntercept\",\"params\":{\"intercept\":\"int-1\"}}",
            "{\"id\":42,\"method\":\"network.continueRequest\",\"params\":{\"request\":\"req-1\",\"method\":\"POST\",\"headers\":[{\"name\":\"X-Test\",\"value\":{\"type\":\"string\",\"value\":\"1\"}}]}}",
            "{\"id\":43,\"method\":\"network.continueResponse\",\"params\":{\"request\":\"req-1\",\"statusCode\":200,\"reasonPhrase\":\"OK\"}}",
            "{\"id\":44,\"method\":\"network.failRequest\",\"params\":{\"request\":\"req-1\"}}",
            "{\"id\":45,\"method\":\"network.provideResponse\",\"params\":{\"request\":\"req-1\",\"statusCode\":201,\"body\":{\"type\":\"base64\",\"value\":\"aGk=\"}}}",
        ];
        for (raw of net_cmds) {
            const out = conn.handleRawJson(raw, *reg) catch unreachable;
            expect_eq(out.target == .AutomationBackend, true);
            expect_eq(out.domain == .Network, true);
        }
        const bad_phase = conn.handleRawJson("{\"id\":46,\"method\":\"network.addIntercept\",\"params\":{\"phases\":[\"invalidPhase\"]}}", *reg) catch unreachable;
        expect_eq(bad_phase.target == .Error, true);

        // Network events
        const net_req = BidiNetworkRequestData{ request: "req-1", url: "https://example.com/api", method: "GET" };
        const net_resp = BidiNetworkResponseData{ url: "https://example.com/api", status: 200, status_text: "OK" };
        const ev_brs = buildNetworkEvent(alloc, "network.beforeRequestSent", "ctx-1", false, null, 0, net_req, null, null, 1000) catch unreachable;
        expect_eq(eqStr(ev_brs.get("method").?.asString().?, "network.beforeRequestSent"), true);
        const ev_rc = buildNetworkEvent(alloc, "network.responseCompleted", "ctx-1", false, null, 0, net_req, net_resp, null, 1005) catch unreachable;
        expect_eq(ev_rc.get("params").?.get("response").?.get("status").?.asNumber().?, 200.0);
        const ev_fe = buildNetworkEvent(alloc, "network.fetchError", "ctx-1", false, null, 0, net_req, null, "net::ERR_FAILED", 1010) catch unreachable;
        expect_eq(eqStr(ev_fe.get("params").?.get("errorText").?.asString().?, "net::ERR_FAILED"), true);

        // Input commands -> InputBackend
        const inp_cmds: [3][]const u8 = [
            "{\"id\":50,\"method\":\"input.performActions\",\"params\":{\"context\":\"ctx-1\",\"actions\":[{\"type\":\"key\",\"id\":\"kb1\",\"actions\":[{\"type\":\"keyDown\",\"value\":\"a\"}]}]}}",
            "{\"id\":51,\"method\":\"input.releaseActions\",\"params\":{\"context\":\"ctx-1\"}}",
            "{\"id\":52,\"method\":\"input.setFiles\",\"params\":{\"context\":\"ctx-1\",\"element\":{\"sharedId\":\"node-1\"},\"files\":[\"/tmp/a.txt\"]}}",
        ];
        for (raw of inp_cmds) {
            const out = conn.handleRawJson(raw, *reg) catch unreachable;
            expect_eq(out.target == .InputBackend, true);
            expect_eq(out.domain == .Input, true);
        }

        // Storage commands + PartitionDescriptor + unable to set cookie rule
        const st_cmds: [3][]const u8 = [
            "{\"id\":60,\"method\":\"storage.getCookies\",\"params\":{\"partition\":{\"type\":\"context\",\"context\":\"ctx-1\"},\"filter\":{\"name\":\"sid\",\"sameSite\":\"lax\"}}}",
            "{\"id\":61,\"method\":\"storage.setCookie\",\"params\":{\"partition\":{\"type\":\"storageKey\",\"userContext\":\"default\",\"sourceOrigin\":\"https://example.com\"},\"cookie\":{\"name\":\"sid\",\"value\":{\"type\":\"string\",\"value\":\"abc\"},\"domain\":\"example.com\",\"secure\":true,\"sameSite\":\"strict\"}}}",
            "{\"id\":62,\"method\":\"storage.deleteCookies\",\"params\":{\"partition\":{\"type\":\"storageKey\",\"userContext\":\"default\"},\"filter\":{\"domain\":\"example.com\"}}}",
        ];
        for (raw of st_cmds) {
            const out = conn.handleRawJson(raw, *reg) catch unreachable;
            expect_eq(out.target == .AutomationBackend, true);
            expect_eq(out.domain == .Storage, true);
        }
        // goog:hasCrossSiteAncestor without sourceOrigin => unable to set cookie
        const bad_cookie = conn.handleRawJson(
            "{\"id\":63,\"method\":\"storage.setCookie\",\"params\":{\"partition\":{\"type\":\"storageKey\",\"goog:hasCrossSiteAncestor\":true},\"cookie\":{\"name\":\"a\",\"value\":{\"type\":\"string\",\"value\":\"1\"},\"domain\":\"example.com\"}}}",
            *reg,
        ) catch unreachable;
        expect_eq(bad_cookie.target == .Error, true);
        expect_eq(eqStr(bad_cookie.response.get("error").?.asString().?, "unable to set cookie"), true);

        const part_json = JSON.parse(alloc, "{\"type\":\"storageKey\",\"userContext\":\"uc-1\",\"sourceOrigin\":\"https://sub.example.com\"}") catch unreachable;
        const part = parsePartitionDescriptor(part_json);
        expect_eq(part.ok, true);
        expect_eq(part.partition.kind == .StorageKey, true);
        const pk = encodePartitionKey(alloc, part.partition) catch unreachable;
        expect_eq(eqStr(pk.get("userContext").?.asString().?, "uc-1"), true);
        expect_eq(eqStr(pk.get("sourceOrigin").?.asString().?, "https://sub.example.com"), true);

        const cookie_wire = encodeBidiCookie(alloc, BidiCookie{
            name: "tok",
            value: BidiBytesValue{ is_base64: false, value: "xyz" },
            domain: "example.com",
            same_site: "lax",
        }) catch unreachable;
        expect_eq(cookie_wire.get("size").?.asNumber().?, 6.0);

        // Log domain events (Console + Javascript with StackTrace)
        const frames: [1]BidiStackFrame = [
            BidiStackFrame{ column_number: 12, function_name: "run", line_number: 42, url: "https://example.com/app.js" },
        ];
        const trace = BidiStackTrace{ call_frames: frames[0..] };
        const console_ev = buildConsoleLogEntryEvent(alloc, BidiConsoleLogEntry{
            level: BidiLogLevel.fromConsoleType("warning"),
            source: BidiLogSource{ realm: "realm-1", context: "ctx-1" },
            text: "deprecation warning",
            timestamp: 1700000001000,
            method: "warn",
            stack_trace: trace,
        }) catch unreachable;
        expect_eq(eqStr(console_ev.get("method").?.asString().?, "log.entryAdded"), true);
        expect_eq(eqStr(console_ev.get("params").?.get("type").?.asString().?, "console"), true);
        expect_eq(eqStr(console_ev.get("params").?.get("level").?.asString().?, "warn"), true);

        const js_ev = buildJavascriptLogEntryEvent(alloc, BidiJavascriptLogEntry{
            level: .Error,
            source: BidiLogSource{ realm: "realm-1", context: "ctx-1" },
            text: "TypeError: boom",
            timestamp: 1700000002000,
            stack_trace: trace,
        }) catch unreachable;
        expect_eq(eqStr(js_ev.get("params").?.get("type").?.asString().?, "javascript"), true);
        expect_eq(js_ev.get("params").?.get("stackTrace").?.get("callFrames").?.asArray().?.len, 1 as usize);
}

fn runTest7(): void! {
    let arena = std.heap.ArenaAllocator.init(std.heap.page_allocator);
    defer arena.deinit();
    const alloc = arena.allocator();

        let reg = BidiSessionRegistry.init(alloc);
        defer reg.deinit();
        let conn = BidiConnectionState.init(alloc) catch unreachable;
        defer conn.deinit();
        * = conn.handleRawJson("{\"id\":1,\"method\":\"session.new\",\"params\":{}}", *reg) catch unreachable;

        // Register top-level frame, child iframe, and another top-level frame in separate userContext
        conn.recordKnownContext("TOP-1", null, "TOP-1", "default") catch unreachable;
        conn.recordKnownContext("CHILD-1", "TOP-1", "TOP-1", "default") catch unreachable;
        conn.recordKnownContext("TOP-2", null, "TOP-2", "uc-isolated") catch unreachable;

        // Subscribe to module-level "browsingContext" for TOP-1 on channel "alpha"
        const sub1 = conn.handleRawJson(
            "{\"id\":2,\"method\":\"session.subscribe\",\"params\":{\"events\":[\"browsingContext\"],\"contexts\":[\"TOP-1\"]},\"goog:channel\":\"alpha\"}",
            *reg,
        ) catch unreachable;
        expect_eq(eqStr(sub1.response.get("type").?.asString().?, "success"), true);
        const sub1_id = sub1.response.get("result").?.get("subscription").?.asString().?;
        expect_eq(sub1_id.len > 0, true);
        expect_eq(eqStr(sub1.response.get("goog:channel").?.asString().?, "alpha"), true);

        // Subscribe to "log.entryAdded" for userContext "uc-isolated" on channel "beta"
        const sub2 = conn.handleRawJson(
            "{\"id\":3,\"method\":\"session.subscribe\",\"params\":{\"events\":[\"log.entryAdded\"],\"userContexts\":[\"uc-isolated\"]},\"goog:channel\":\"beta\"}",
            *reg,
        ) catch unreachable;
        expect_eq(eqStr(sub2.response.get("type").?.asString().?, "success"), true);

        // Child frame navigation event should match TOP-1 subscription and get tagged with channel "alpha"
        const child_nav = buildBrowsingContextNavigationEvent(alloc, "browsingContext.load", "CHILD-1", "nav-9", "https://child.test", 100) catch unreachable;
        const routed_nav = conn.routeEvent(child_nav) catch unreachable;
        expect_eq(routed_nav.len, 1 as usize);
        expect_eq(eqStr(routed_nav[0].get("goog:channel").?.asString().?, "alpha"), true);

        // TOP-2 navigation event should NOT match TOP-1 subscription
        const other_nav = buildBrowsingContextNavigationEvent(alloc, "browsingContext.load", "TOP-2", "nav-10", "https://other.test", 101) catch unreachable;
        const routed_other = conn.routeEvent(other_nav) catch unreachable;
        expect_eq(routed_other.len, 0 as usize);

        // Log event in TOP-2 (uc-isolated) matches sub2 on channel "beta"
        const log_ev = buildConsoleLogEntryEvent(alloc, BidiConsoleLogEntry{
            level: .Info,
            source: BidiLogSource{ realm: "r-2", context: "TOP-2" },
            text: "isolated log",
            timestamp: 102,
        }) catch unreachable;
        const routed_log = conn.routeEvent(log_ev) catch unreachable;
        expect_eq(routed_log.len, 1 as usize);
        expect_eq(eqStr(routed_log[0].get("goog:channel").?.asString().?, "beta"), true);

        // Buffered replay: buffer event, replay once -> delivered; replay again -> empty
        * = conn.subscriptions.bufferEvent(log_ev) catch unreachable;
        const replay1 = conn.subscriptions.replayBufferedEvents(alloc, conn.frame_index) catch unreachable;
        expect_eq(replay1.len, 1 as usize);
        expect_eq(eqStr(replay1[0].get("goog:channel").?.asString().?, "beta"), true);
        const replay2 = conn.subscriptions.replayBufferedEvents(alloc, conn.frame_index) catch unreachable;
        expect_eq(replay2.len, 0 as usize);

        // Unsubscribe by subscription ID
        const unsub_raw = std.fmt.allocPrint(alloc, "{{\"id\":4,\"method\":\"session.unsubscribe\",\"params\":{{\"subscriptions\":[\"{s}\"]}}}}", .{sub1_id}) catch unreachable;
        const unsub_res = conn.handleRawJson(unsub_raw, *reg) catch unreachable;
        expect_eq(eqStr(unsub_res.response.get("type").?.asString().?, "success"), true);
        const routed_after = conn.routeEvent(child_nav) catch unreachable;
        expect_eq(routed_after.len, 0 as usize);

        // Global subscribe & unsubscribe by event name
        const sub_g = conn.handleRawJson("{\"id\":5,\"method\":\"session.subscribe\",\"params\":{\"events\":[\"network\"]}}", *reg) catch unreachable;
        expect_eq(eqStr(sub_g.response.get("type").?.asString().?, "success"), true);
        const unsub_g = conn.handleRawJson("{\"id\":6,\"method\":\"session.unsubscribe\",\"params\":{\"events\":[\"network\"]}}", *reg) catch unreachable;
        expect_eq(eqStr(unsub_g.response.get("type").?.asString().?, "success"), true);

        // Unsubscribing non-existent event fails with invalid argument
        const unsub_missing = conn.handleRawJson("{\"id\":7,\"method\":\"session.unsubscribe\",\"params\":{\"events\":[\"network.fetchError\"]}}", *reg) catch unreachable;
        expect_eq(eqStr(unsub_missing.response.get("error").?.asString().?, "invalid argument"), true);

        // Verify registry lookup coverage
        expect_eq(BidiProtocolRegistry.lookupCommand("script.evaluate").?.domain == .Script, true);
        expect_eq(BidiProtocolRegistry.lookupCommand("storage.setCookie").?.domain == .Storage, true);
        expect_eq(BidiProtocolRegistry.lookupCommand("input.setFiles").?.is_input, true);
}

fn main() {
    test("1. ErrorCode table — all 20 W3C BiDi standard error codes roundtrip", () => {
        try runTest1();
    });
    test("2. Core message frames — Command, SuccessResponse, ErrorResponse, Event JSON codec & strict validation", () => {
        try runTest2();
    });
    test("3. Domain 1 (session) — status, new with capabilities negotiation, end & sessionless guards", () => {
        try runTest3();
    });
    test("4. Domain 2 (browsingContext) — all 11 commands validation & lifecycle events", () => {
        try runTest4();
    });
    test("5. Domain 3 (script) — commands, RemoteValue/LocalValue codec, deepSerialized normalization & events", () => {
        try runTest5();
    });
    test("6. Domains 4, 5, 6, 7 (network, input, storage, log) — commands, PartitionDescriptor & events", () => {
        try runTest6();
    });
    test("7. Subscription manager — module unrolling, global/context/child-frame/userContext/channel routing & buffered replay", () => {
        try runTest7();
    });
}
