// cap/test/testPkgUtoipaGen.cp — Comprehensive tests for utoipa-gen package
import { test, expect } from "cap:test";
import {
    TextBuf,
    strContains,
    DiagnosticBag,
    KnownFormat,
    SchemaTypeKind,
    resolveTypeName,
    ParsedTypeTree,
    parseStructToSchema,
    parseEnumToSchema,
    ParameterIn,
    ParameterSpec,
    HttpMethod,
    OperationSpec,
    ResponseSpec,
    RequestBodySpec,
    OpenApiDocument,
    ContactSpec,
    ServerSpec,
    ServerVariableSpec,
    SecuritySchemeSpec,
    SecurityRequirementSpec,
    TagSpec,
    validateOpenApiDocument,
    lintOpenApiDocument,
    JsonDoc,
    convertJsonToYaml,
    verifyBalancedJson,
    downgradeNullableTo30,
    normalizeAxumPath,
    normalizeRocketPath,
    ParsedPathAttr,
    RuntimeExpression,
    RuntimeExprKind,
    SchemaGraph,
    isValidUuid,
    isValidDateTime,
    isValidEmail,
    isValidIpv4,
    emitToSchemaImpl,
    emitAllTsDefinitions,
    CargoPkgMetadata,
    lookupHttpStatus,
    lookupMimeMeta,
    lookupStandardHeader,
} from "utoipa-gen";
import { Vec } from "cap:collections";

test("utoipa-gen: parseStructToSchema, parseEnumToSchema, OpenApiDocument JSON & YAML emission", () => {
    let diags = DiagnosticBag.new();
    defer diags.deinit();

    const user_src = "#[serde(rename_all = \"camelCase\", deny_unknown_fields)]\n"
        + "pub struct User {\n"
        + "    pub user_id: Uuid,\n"
        + "    #[schema(min_length = 3, max_length = 64, example = \"alice\")]\n"
        + "    pub display_name: String,\n"
        + "    pub email: Option<String>,\n"
        + "    pub roles: Vec<Role>,\n"
        + "}\n";

    let user_opt = parseStructToSchema(user_src, *diags);
    expect(user_opt != null).toBe(true);
    expect(diags.hasErrors()).toBe(false);

    const role_src = "#[serde(rename_all = \"snake_case\")]\n"
        + "pub enum Role {\n"
        + "    Admin,\n"
        + "    PowerUser,\n"
        + "    Guest,\n"
        + "}\n";

    let role_opt = parseEnumToSchema(role_src, *diags);
    expect(role_opt != null).toBe(true);

    let doc = OpenApiDocument.new("PetStore API", "1.0.0");
    defer doc.deinit();
    doc.info.description = "OpenAPI 3.1 test specification";
    doc.info.contact = ContactSpec.parseAuthor("Alice Dev <alice@example.com>");
    expect(doc.info.contact.name == "Alice Dev").toBe(true);
    expect(doc.info.contact.email == "alice@example.com").toBe(true);

    let srv = ServerSpec.new("https://{env}.api.example.com/v1", "API Server");
    srv.addVariable(ServerVariableSpec.new("env", "prod", "Deployment environment"));
    doc.addServer(srv);
    doc.addTag(TagSpec.new("users", "User management endpoints"));
    doc.addSecurityScheme(SecuritySchemeSpec.bearerJwt("bearerAuth"));

    if (u := user_opt) {
        let code_buf = TextBuf.new();
        defer code_buf.deinit();
        emitToSchemaImpl(u, *code_buf);
        expect(strContains(code_buf.asSlice(), "impl utoipa::ToSchema for User")).toBe(true);
        doc.addStructSchema(u);
    }
    if (r := role_opt) {
        doc.addEnumSchema(r);
    }

    let op = OperationSpec.new(HttpMethod.Get, "/users/{id}", "get_user");
    op.summary = "Fetch a user by ID";
    op.addTag("users");
    op.addParameter(ParameterSpec.new("id", ParameterIn.Path, "Uuid", true));
    op.addResponse(ResponseSpec.withJsonBody("200", "User found", "User"), *diags);
    op.addSecurity(SecurityRequirementSpec.new("bearerAuth"));
    doc.addOperation(op);

    let json_buf = TextBuf.new();
    defer json_buf.deinit();
    let refs = doc.emitJson(*json_buf, *diags);
    defer refs.deinit();
    let js = json_buf.asSlice();
    expect(verifyBalancedJson(js)).toBe(true);
    expect(strContains(js, "\"openapi\": \"3.1.0\"")).toBe(true);
    expect(strContains(js, "\"displayName\"")).toBe(true);
    expect(strContains(js, "\"power_user\"")).toBe(true);

    // Validate document
    let vrep = validateOpenApiDocument(doc, *diags);
    expect(vrep.is_valid).toBe(true);
    expect(vrep.unresolved_ref_count == 0).toBe(true);
    expect(vrep.missing_security_scheme_count == 0).toBe(true);
    expect(vrep.missing_server_var_count == 0).toBe(true);

    // Parse with JsonDoc + RFC 6901 JSON Pointer
    let jdoc = JsonDoc.parse(js);
    defer jdoc.deinit();
    expect(jdoc.valid).toBe(true);
    let title_node = jdoc.resolvePointer("#/info/title");
    expect(title_node != null).toBe(true);

    // Convert to YAML 1.2
    let yaml_buf = TextBuf.new();
    defer yaml_buf.deinit();
    expect(convertJsonToYaml(js, *yaml_buf)).toBe(true);
    expect(strContains(yaml_buf.asSlice(), "openapi: 3.1.0")).toBe(true);

    // Downgrade OpenAPI 3.1 nullable to 3.0.3
    let json30 = TextBuf.new();
    defer json30.deinit();
    downgradeNullableTo30(js, *json30);
    expect(strContains(json30.asSlice(), "\"nullable\": true")).toBe(true);

    // Emit TypeScript definitions
    let ts_buf = TextBuf.new();
    defer ts_buf.deinit();
    emitAllTsDefinitions(doc, *ts_buf);
    expect(strContains(ts_buf.asSlice(), "export interface User")).toBe(true);

    // Lint check
    let lint = lintOpenApiDocument(doc);
    defer lint.deinit();
    expect(lint.error_count == 0).toBe(true);
});

test("utoipa-gen: PathAttr parser, Axum/Rocket route normalization, SchemaGraph, and format validators", () => {
    let diags = DiagnosticBag.new();
    defer diags.deinit();

    let pa = ParsedPathAttr.parse("post, path = \"/items\", tag = \"items\", request_body = NewItem, responses((status = 201, description = \"Created\", body = Item))", *diags);
    defer pa.deinit();
    expect(pa.has_method).toBe(true);
    expect(pa.method == HttpMethod.Post).toBe(true);
    expect(pa.path == "/items").toBe(true);
    expect(pa.response_specs.len == 1).toBe(true);

    let ax_buf = TextBuf.new();
    defer ax_buf.deinit();
    normalizeAxumPath("/orgs/:org_id/members/:user_id", *ax_buf);
    expect(ax_buf.asSlice() == "/orgs/{org_id}/members/{user_id}").toBe(true);

    let rk_buf = TextBuf.new();
    defer rk_buf.deinit();
    let qps = Vec<string>.new();
    defer qps.deinit();
    normalizeRocketPath("/items/<id>?<page>&<limit>", *rk_buf, *qps);
    expect(rk_buf.asSlice() == "/items/{id}").toBe(true);
    expect(qps.len == 2).toBe(true);

    // RuntimeExpression
    let expr = RuntimeExpression.parse("$response.body#/id");
    expect(expr.isValid()).toBe(true);
    expect(expr.kind == RuntimeExprKind.ResponseBody).toBe(true);

    // SchemaGraph cycle & transitive dependency check
    let sg = SchemaGraph.new();
    defer sg.deinit();
    sg.addDependency("Order", "User", "buyer", false);
    sg.addDependency("Order", "LineItem", "items", false);
    sg.addDependency("LineItem", "Product", "product", false);
    expect(sg.hasCycle()).toBe(false);
    let deps = sg.collectTransitiveDeps("Order");
    defer deps.deinit();
    expect(deps.len == 4).toBe(true);

    // Format validators & metadata lookups
    expect(isValidUuid("550e8400-e29b-41d4-a716-446655440000")).toBe(true);
    expect(isValidDateTime("2025-05-01T12:30:00Z")).toBe(true);
    expect(isValidEmail("dev@example.org")).toBe(true);
    expect(isValidIpv4("192.168.1.1")).toBe(true);
    expect(lookupHttpStatus(404) != null).toBe(true);
    expect(lookupMimeMeta("application/json") != null).toBe(true);
    expect(lookupStandardHeader("Authorization") != null).toBe(true);

    let cargo_meta = CargoPkgMetadata.new("my-api", "0.2.0");
    cargo_meta.pkg_license = "MIT OR Apache-2.0";
    let info = cargo_meta.toInfoSpec();
    expect(info.license.identifier == "MIT OR Apache-2.0").toBe(true);
});
