// cap/test/testPkgRmcp.cp — Comprehensive test suite for packages/rmcp (crates.io/rmcp@3.13.0)

const std = @import("std");
import {
    RMCP_VERSION,
    LATEST_PROTOCOL_VERSION,
    ProtocolVersion,
    protocolVersionStr,
    parseProtocolVersion,
    ERR_METHOD_NOT_FOUND,
    ErrorData,
    RequestId,
    JsonRpcRequest,
    JsonRpcResponse,
    Implementation,
    ClientCapabilities,
    ServerCapabilities,
    InitializeRequestParam,
    LoggingLevel,
    loggingLevelStr,
    Tool,
    Resource,
    Prompt,
    ElicitationFieldType,
    ElicitationSchema,
    SkillDescriptor,
    TaskStatus,
    HEADER_MCP_SESSION_ID,
    OAuthMetadata,
    OAuthToken,
    PkceChallenge,
    SseEvent,
    LocalSessionManager,
    McpServer,
    RMCP_SPEC_01_COUNT,
    confCount01,
} from "../../packages/rmcp/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main() {
    assertTrue(std.mem.eql(u8, RMCP_VERSION, "3.13.0"), "rmcp version");
    assertTrue(std.mem.eql(u8, LATEST_PROTOCOL_VERSION, "2025-11-25"), "latest protocol version");
    assertTrue(parseProtocolVersion("2025-03-26") != null, "parse protocol version");
    assertTrue(std.mem.eql(u8, protocolVersionStr(ProtocolVersion.V2025_11_25), "2025-11-25"), "protocolVersionStr");
    assertTrue(std.mem.eql(u8, loggingLevelStr(LoggingLevel.Warning), "warning"), "loggingLevelStr");

    // 1. JSON-RPC 2.0 request/response formatting
    let id1 = RequestId.number(42);
    assertTrue(id1.equals(RequestId.number(42)), "RequestId eq");
    let req = JsonRpcRequest.init(id1, "tools/list", "{}");
    let jbuf = std.mem.zeroes([512]u8);
    let jlen = req.formatJson(jbuf[0..512]);
    assertTrue(jlen > 20, "jsonrpc request formatted");
    assertTrue(std.mem.indexOf(u8, jbuf[0..jlen], "tools/list") != null, "request contains method");

    let resp = JsonRpcResponse.fail(id1, ErrorData.methodNotFound("no such method"));
    assertTrue(resp.is_error && resp.err.code == ERR_METHOD_NOT_FOUND, "error response");
    let rlen = resp.formatJson(jbuf[0..512]);
    assertTrue(std.mem.indexOf(u8, jbuf[0..rlen], "-32601") != null, "response contains -32601");

    // 2. OAuth 2.1, PKCE S256, SSE & Session Manager
    assertTrue(std.mem.eql(u8, HEADER_MCP_SESSION_ID, "Mcp-Session-Id"), "header const");
    let meta = OAuthMetadata.init("https://auth.example.com", "https://auth.example.com/authorize", "https://auth.example.com/token");
    assertTrue(meta.validate(), "oauth metadata valid");

    let tok = OAuthToken.bearer("secret_tok", 3600, 1000);
    assertTrue(!tok.isExpired(2000, 60), "token not expired");
    assertTrue(tok.isExpired(4600, 60), "token expired");

    let pkce = PkceChallenge.generate("verifier-seed-0123456789abcdef");
    assertTrue(pkce.challengeHex().len == 64, "PKCE S256 challenge 64 hex chars");

    let sse = SseEvent.parse("id: 7\nevent: message\ndata: {\"ok\":true}\nretry: 500\n");
    assertTrue(std.mem.eql(u8, sse.event_id, "7"), "sse id");
    assertTrue(std.mem.eql(u8, sse.event_type, "message"), "sse event");
    assertTrue(std.mem.eql(u8, sse.data, "{\"ok\":true}"), "sse data");
    assertTrue(sse.retry_ms == 500, "sse retry");

    let sm = LocalSessionManager.init();
    assertTrue(sm.createSession("sess-1", "2025-11-25", 100), "create session");
    assertTrue(sm.hasSession("sess-1") && sm.activeCount() == 1, "session active");
    assertTrue(sm.closeSession("sess-1") && sm.activeCount() == 0, "session closed");

    // 3. ElicitationSchema, Skills, Tasks & Full McpServer Lifecycle
    let elic = ElicitationSchema.init("ConfirmAction");
    assertTrue(elic.addField("confirm", ElicitationFieldType.Boolean, true, "Proceed?"), "elicitation addField");
    assertTrue(elic.field_count == 1, "elicitation field_count");

    let srv = McpServer.init("demo-mcp-server", "1.0.0");
    assertTrue(srv.tools.addTool(Tool.init("echo", "Echo input", "{\"type\":\"object\"}")), "add tool");
    assertTrue(srv.resources.addResource(Resource.init("file:///readme.md", "readme", "text/markdown", "# Hello MCP")), "add resource");
    assertTrue(srv.prompts.addPrompt(Prompt.init("summarize", "Summarize text", "Please summarize:")), "add prompt");
    assertTrue(srv.skills.register(SkillDescriptor.init("sk-1", "Code Review", "1.0", "Reviews code")), "register skill");

    let init_req = InitializeRequestParam.init(Implementation.init("demo-client", "0.1.0"));
    let init_res = srv.handleInitialize(init_req);
    assertTrue(srv.initialized && init_res.capabilities.tools_enabled, "server initialized");

    let ping_res = srv.handleRequest(JsonRpcRequest.init(RequestId.number(1), "ping", "{}"));
    assertTrue(!ping_res.is_error, "ping ok");

    let tool_res = srv.callTool("echo", "{\"msg\":\"hi\"}");
    assertTrue(!tool_res.is_error && std.mem.eql(u8, tool_res.firstText(), "{\"msg\":\"hi\"}"), "callTool echo");
    let bad_tool = srv.callTool("unknown", "{}");
    assertTrue(bad_tool.is_error, "unknown tool fails");

    if (body := srv.resources.readResource("file:///readme.md")) {
        assertTrue(std.mem.eql(u8, body, "# Hello MCP"), "readResource");
    } else {
        assertTrue(false, "readResource missing");
    }
    assertTrue(srv.prompts.getPrompt("summarize") != null, "getPrompt");
    assertTrue(srv.skills.find("sk-1") != null, "find skill");

    let tid = srv.tasks.spawn("tools/call");
    assertTrue(srv.tasks.complete(tid, "done"), "task complete");
    if (st := srv.tasks.getStatus(tid)) {
        assertTrue(st == TaskStatus.Completed, "task status completed");
    }

    assertTrue(RMCP_SPEC_01_COUNT > 0 && confCount01() > 0, "spec & conformance counts");

    std.debug.print("PASS testPkgRmcp (all assertions succeeded)\n", .{});
}
