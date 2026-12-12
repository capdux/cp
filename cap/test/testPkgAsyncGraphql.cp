// Comprehensive test suite for packages/async-graphql (async-graphql@7.2.1 pure-CP port)
const std = @import("std");
import {
    GqlErr,
    Pos,
    Value,
    GqlParser,
    Registry,
    MetaType,
    MetaField,
    analyzeDocument,
    validateDocument,
    Request,
    Response,
    Schema,
    DataLoaderCache,
    WsMessageType,
    encodeWsGqlMessage,
    validateMinimum,
    validateMaximum,
    validateMultipleOf,
    validateEmail,
    validateUrl,
    buildGraphiQLHtml,
    ApolloTracingConfig,
    FederationServiceMeta,
    ConnectionArgsDto,
    QueryCostConfig,
} from "async-graphql";

fn assertEq(cond: bool, msg: string) {
    if (!cond) {
        std.debug.print("ASSERT FAILED: {s}\n", .{msg});
        std.process.exit(1);
    }
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Build GraphQL Schema + Registry + SDL export
    let schema = Schema.init(alloc, "Query")?;
    defer schema.deinit();

    let user_type = MetaType.init(alloc, .Object, "User")?;
    user_type.addField(alloc, MetaField.init(alloc, "id", "ID!")?)?;
    user_type.addField(alloc, MetaField.init(alloc, "name", "String!")?)?;
    user_type.addField(alloc, MetaField.init(alloc, "email", "String!")?)?;
    schema.registry.registerType(user_type)?;

    let query_type = MetaType.init(alloc, .Object, "Query")?;
    let user_field = MetaField.init(alloc, "user", "User")?;
    user_field.addArg(alloc, "id", "ID!")?;
    query_type.addField(alloc, user_field)?;
    query_type.addField(alloc, MetaField.init(alloc, "version", "String!")?)?;
    schema.registry.registerType(query_type)?;

    const sdl_str = schema.sdl(alloc)?;
    defer alloc.free(sdl_str);
    assertEq(std.mem.indexOf(u8, sdl_str, "type User {") != null, "SDL contains type User");
    assertEq(std.mem.indexOf(u8, sdl_str, "user(id: ID!): User") != null, "SDL contains user(id: ID!): User");

    // Populate root data
    let u_obj = Value.objectVal();
    u_obj.objectSet(alloc, "id", Value.stringVal(alloc, "u-42")?)?;
    u_obj.objectSet(alloc, "name", Value.stringVal(alloc, "Ada Lovelace")?)?;
    u_obj.objectSet(alloc, "email", Value.stringVal(alloc, "ada@example.com")?)?;
    schema.setRootField("user", u_obj)?;
    schema.setRootField("version", Value.stringVal(alloc, "7.2.1")?)?;

    // 2. Execute GraphQL query with Alias, Fragment Spread, @include/@skip directives, Variables, and __typename
    const q =
        "query GetUser($showEmail: Boolean!) { " ++
        "  __typename " ++
        "  ver: version " ++
        "  user(id: \"u-42\") { " ++
        "    ...UserFields " ++
        "    email @include(if: $showEmail) " ++
        "    hidden: name @skip(if: true) " ++
        "  } " ++
        "} " ++
        "fragment UserFields on User { id name }";

    let vars = Value.objectVal();
    defer vars.deinit(alloc);
    vars.objectSet(alloc, "showEmail", Value.boolean(true))?;

    let resp = schema.execute(alloc, Request{
        query: q,
        operation_name: "GetUser",
        variables: vars,
    })?;
    defer resp.deinit();
    assertEq(resp.isOk(), "GraphQL execution ok");
    const resp_json = resp.toJson(alloc)?;
    defer alloc.free(resp_json);
    assertEq(std.mem.indexOf(u8, resp_json, "\"__typename\":\"Query\"") != null, "__typename == Query");
    assertEq(std.mem.indexOf(u8, resp_json, "\"ver\":\"7.2.1\"") != null, "alias ver == 7.2.1");
    assertEq(std.mem.indexOf(u8, resp_json, "\"name\":\"Ada Lovelace\"") != null, "fragment spread UserFields");
    assertEq(std.mem.indexOf(u8, resp_json, "\"email\":\"ada@example.com\"") != null, "@include(if: $showEmail) included email");
    assertEq(std.mem.indexOf(u8, resp_json, "\"hidden\"") == null, "@skip(if: true) skipped hidden");

    // 3. Depth & Complexity Limits enforcement
    schema.limitDepth(1);
    let deep_resp = schema.execute(alloc, Request.init("{ user { id } }"))?;
    defer deep_resp.deinit();
    assertEq(!deep_resp.isOk(), "depth limit rejects nested query");

    // 4. DataLoaderCache, WebSocket graphql-transport-ws, Validators, GraphiQL HTML
    let dl = DataLoaderCache.init(alloc);
    defer dl.deinit();
    dl.put("user:1", Value.stringVal(alloc, "Alice")?)?;
    const hit = dl.get("user:1") orelse unreachable;
    assertEq(std.mem.eql(u8, hit.str_val, "Alice") && dl.hits == 1, "DataLoaderCache hit");

    const ws_msg = encodeWsGqlMessage(alloc, .Subscribe, "sub-1", "{\"query\":\"subscription { ping }\"}")?;
    defer alloc.free(ws_msg);
    assertEq(std.mem.indexOf(u8, ws_msg, "\"type\":\"subscribe\"") != null, "graphql-transport-ws subscribe frame");
    assertEq((WsMessageType.parse("connection_ack")?) == .ConnectionAck, "WsMessageType parse");

    assertEq(validateEmail("ada@example.com") && !validateEmail("invalid"), "validateEmail");
    assertEq(validateUrl("https://graphql.org") && !validateUrl("ftp://x"), "validateUrl");
    assertEq(validateMinimum(10, 5) && validateMaximum(10, 20) && validateMultipleOf(15, 5), "numeric validators");

    const html = buildGraphiQLHtml(alloc, "/graphql", "CP GraphiQL")?;
    defer alloc.free(html);
    assertEq(std.mem.indexOf(u8, html, "data-endpoint=\"/graphql\"") != null, "GraphiQL HTML builder");

    let trace_cfg = ApolloTracingConfig.init();
    * = trace_cfg.withDurationNs(12345);
    const trace_json = trace_cfg.toJson(alloc)?;
    defer alloc.free(trace_json);
    assertEq(std.mem.indexOf(u8, trace_json, "\"duration_ns\":12345") != null, "ApolloTracingConfig JSON");

    std.debug.print("ASYNC_GRAPHQL_TEST_PASS\n", .{});
}
