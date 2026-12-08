// cap/test/testPkgUtoipa.cp — Comprehensive tests for utoipa@6.0.0 OpenAPI 3.1/3.2 package
const std = @import("std");
import { expect } from "cap:test";
import {
    EXTENSION_PREFIX,
    isValidJson,
    jsonNull,
    jsonBool,
    jsonNumber,
    jsonString,
    OpenApiVersion,
    Deprecated,
    Required,
    Number,
    HttpMethod,
    ParameterIn,
    ParameterStyle,
    Extensions,
    ExtensionsBuilder,
    ExternalDocs,
    ExternalDocsBuilder,
    Tag,
    TagBuilder,
    Xml,
    XmlBuilder,
    Contact,
    ContactBuilder,
    License,
    LicenseBuilder,
    Info,
    InfoBuilder,
    ServerVariable,
    ServerVariableBuilder,
    Server,
    ServerBuilder,
    SecurityRequirement,
    ScopeEntry,
    Scopes,
    Implicit,
    AuthorizationCode,
    DeviceAuthorization,
    Password,
    ClientCredentials,
    Flow,
    OAuth2,
    OpenIdConnect,
    HttpAuthScheme,
    Http,
    HttpBuilder,
    ApiKeyValue,
    ApiKey,
    MutualTls,
    SecurityScheme,
    Type,
    SchemaType,
    KnownFormat,
    SchemaFormat,
    DiscriminatorMappingEntry,
    Discriminator,
    Ref,
    RefBuilder,
    AdditionalProperties,
    ArrayItems,
    Object,
    Array,
    Schema,
    RefOrSchema,
    ObjectBuilder,
    ArrayBuilder,
    objectToArray,
    empty,
    OneOfBuilder,
    AllOfBuilder,
    AnyOfBuilder,
    schemaToJson,
    schemaToPrettyJson,
    refOrSchemaToJson,
    Example,
    ExampleBuilder,
    RefOrExample,
    HeaderContent,
    RefOrHeaderContent,
    Header,
    HeaderBuilder,
    RefOrHeader,
    Encoding,
    EncodingBuilder,
    Content,
    ContentBuilder,
    RefOrContent,
    Link,
    LinkBuilder,
    RefOrLink,
    RequestBody,
    RequestBodyBuilder,
    Response,
    ResponseBuilder,
    RefOrResponse,
    Responses,
    ResponsesBuilder,
    Parameter,
    ParameterBuilder,
    Callback,
    RefOrCallback,
    Operation,
    OperationBuilder,
    PathItem,
    PathItemBuilder,
    RefOrPathItem,
    Paths,
    PathsBuilder,
    RefOrSecurityScheme,
    Components,
    ComponentsBuilder,
    OpenApi,
    OpenApiBuilder,
    TupleUnit,
    shortSchemaName,
    applyModifier,
    schemaForI32,
    schemaForU64,
    schemaForF64,
    schemaForString,
    schemaForUuid,
    schemaForDateTime,
    schemaForSet,
    schemaForMap,
} from "utoipa";

fn addApiServerModifier(alloc: std.mem.Allocator, doc: *OpenApi): !void {
    doc.has_servers = true;
    try doc.servers.append(alloc, Server.new("/api/v2"));
}

fn customPathComposer(alloc: std.mem.Allocator, base: []const u8, path: []const u8): ![]u8 {
    if (std.mem.eql(u8, path, "/")) {
        return alloc.dupe(u8, base);
    }
    const parts: [2][]const u8 = [ base, path ];
    return std.mem.concat(alloc, u8, parts[0..]);
}

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. OpenApiVersion, Number, Extensions & ExtensionsBuilder
    {
        expect(std.mem.eql(u8, OpenApiVersion.Version31.asStr(), "3.1.0"));
        expect(std.mem.eql(u8, OpenApiVersion.Version32.asStr(), "3.2.0"));
        expect(OpenApiVersion.fromStr("3.1.0").? == OpenApiVersion.Version31);
        expect(OpenApiVersion.fromStr("3.2.1").? == OpenApiVersion.Version32);
        expect(OpenApiVersion.fromStr("3.0.3") == null);
        expect(std.mem.eql(u8, EXTENSION_PREFIX, "x-"));

        let ext_b = ExtensionsBuilder.new(alloc);
        ext_b = try ext_b.add("x-some-extension", jsonString("value"));
        ext_b = try ext_b.add("another-extension", jsonNumber(42.0));
        let ext = ext_b.build();
        defer ext.deinit(alloc);
        expect(ext.len() == 2);
        expect(ext.containsKey("x-some-extension"));
        expect(ext.containsKey("x-another-extension"));
        const ext_json = try ext.toJson(alloc);
        defer alloc.free(ext_json);
        expect(isValidJson(ext_json));
        expect(std.mem.indexOf(u8, ext_json, "\"x-another-extension\":42") != null);
    }

    // 2. Info, Contact, License, ExternalDocs, Tag, Xml
    {
        const contact = ContactBuilder.new()
            .name("Admin")
            .url("https://petapi.example.com")
            .email("admin@petapi.example.com")
            .build();
        const license = LicenseBuilder.new()
            .name("MIT")
            .identifier("MIT")
            .build();
        const info = InfoBuilder.new()
            .title("Pet Store API")
            .version("1.2.0")
            .description("Comprehensive Pet Store OpenAPI 3.1 spec")
            .termsOfService("https://petapi.example.com/tos")
            .contact(contact)
            .license(license)
            .build();
        const info_json = try info.toJson(alloc);
        defer alloc.free(info_json);
        expect(isValidJson(info_json));
        expect(std.mem.indexOf(u8, info_json, "\"title\":\"Pet Store API\"") != null);
        expect(std.mem.indexOf(u8, info_json, "\"identifier\":\"MIT\"") != null);
        expect(std.mem.indexOf(u8, info_json, "\"email\":\"admin@petapi.example.com\"") != null);

        const ed = ExternalDocsBuilder.new()
            .url("https://docs.petapi.example.com")
            .description("External API guide")
            .build();
        const tag = TagBuilder.new()
            .name("pets")
            .summary("Pet endpoints")
            .description("Operations about pets")
            .parent("animals")
            .kind("nav")
            .externalDocs(ed)
            .build();
        const tag_json = try tag.toJson(alloc);
        defer alloc.free(tag_json);
        expect(isValidJson(tag_json));
        expect(std.mem.indexOf(u8, tag_json, "\"externalDocs\":") != null);

        const xml = XmlBuilder.new()
            .name("pet")
            .namespace("https://petapi.example.com/ns")
            .prefix("p")
            .nodeType("element")
            .attribute(false)
            .wrapped(true)
            .build();
        const xml_json = try xml.toJson(alloc);
        defer alloc.free(xml_json);
        expect(isValidJson(xml_json));
        expect(std.mem.indexOf(u8, xml_json, "\"wrapped\":true") != null);
    }

    // 3. Server & ServerVariable substitution
    {
        const v_enum: [2][]const u8 = [ "v1", "v2" ];
        let vb = ServerVariableBuilder.new().defaultValue("v1").description("API version");
        vb = try vb.enumValues(alloc, v_enum[0..]);
        let sb = ServerBuilder.new().url("/api/{version}/{env}").description("Main server").name("primary");
        sb = try sb.parameter(alloc, "version", vb.build());
        sb = try sb.parameter(alloc, "env", ServerVariableBuilder.new().defaultValue("prod").build());
        let srv = sb.build();
        defer srv.deinit(alloc);

        const srv_json = try srv.toJson(alloc);
        defer alloc.free(srv_json);
        expect(isValidJson(srv_json));
        expect(std.mem.indexOf(u8, srv_json, "\"url\":\"/api/{version}/{env}\"") != null);
        expect(std.mem.indexOf(u8, srv_json, "\"enum\":[\"v1\",\"v2\"]") != null);
    }

    // 4. Schema: Object, Array, OneOf, AllOf, AnyOf, Discriminator, Ref, KnownFormat, empty()
    {
        let ob = ObjectBuilder.new()
            .withType(Type.Object)
            .title("Pet")
            .description("A pet entity");
        ob = try ob.property(alloc, "id", schemaForU64());
        ob = try ob.property(alloc, "name", schemaForString());
        ob = try ob.property(alloc, "uuid", schemaForUuid());
        ob = try ob.property(alloc, "created_at", schemaForDateTime());
        ob = try ob.required(alloc, "id");
        ob = try ob.required(alloc, "name");
        ob = ob.minimum(Number.fromInt(1)).maximum(Number.fromFloat(100.0)).minProperties(1);
        let pet_schema = ob.toSchema();
        defer pet_schema.deinit(alloc);

        const pet_json = try schemaToJson(alloc, pet_schema);
        defer alloc.free(pet_json);
        expect(isValidJson(pet_json));
        expect(std.mem.indexOf(u8, pet_json, "\"format\":\"uint64\"") != null);
        expect(std.mem.indexOf(u8, pet_json, "\"format\":\"uuid\"") != null);
        expect(std.mem.indexOf(u8, pet_json, "\"maximum\":100") != null);

        // Array with uniqueItems and minItems
        let arr_b = try ArrayBuilder.new().itemsSchema(alloc, RefOrSchema.fromRef(try Ref.fromSchemaName(alloc, "Pet")));
        arr_b = arr_b.minItems(1).maxItems(50).uniqueItems(true);
        let arr_schema = arr_b.toSchema();
        defer arr_schema.deinit(alloc);
        const arr_json = try schemaToJson(alloc, arr_schema);
        defer alloc.free(arr_json);
        expect(isValidJson(arr_json));
        expect(std.mem.indexOf(u8, arr_json, "\"$ref\":\"#/components/schemas/Pet\"") != null);
        expect(std.mem.indexOf(u8, arr_json, "\"uniqueItems\":true") != null);

        // OneOf with Discriminator
        const map_entries: [2]DiscriminatorMappingEntry = [
            DiscriminatorMappingEntry { key: "cat", value: "#/components/schemas/Cat" },
            DiscriminatorMappingEntry { key: "dog", value: "#/components/schemas/Dog" },
        ];
        const disc = try Discriminator.withMapping(alloc, "petType", map_entries[0..]);
        let one_b = OneOfBuilder.new().title("Animal").discriminator(disc).readOnly(true);
        one_b = try one_b.item(alloc, RefOrSchema.fromRef(try Ref.fromSchemaName(alloc, "Cat")));
        one_b = try one_b.item(alloc, RefOrSchema.fromRef(try Ref.fromSchemaName(alloc, "Dog")));
        let one_schema = one_b.toSchema();
        defer one_schema.deinit(alloc);
        const one_json = try schemaToJson(alloc, one_schema);
        defer alloc.free(one_json);
        expect(isValidJson(one_json));
        expect(std.mem.indexOf(u8, one_json, "\"oneOf\":[") != null);
        expect(std.mem.indexOf(u8, one_json, "\"propertyName\":\"petType\"") != null);

        // AllOf & AnyOf & empty()
        let all_b = AllOfBuilder.new().description("Combined");
        all_b = try all_b.item(alloc, schemaForI32());
        let all_schema = all_b.toSchema();
        defer all_schema.deinit(alloc);
        const all_json = try schemaToJson(alloc, all_schema);
        defer alloc.free(all_json);
        expect(std.mem.indexOf(u8, all_json, "\"allOf\":[") != null);

        let any_b = AnyOfBuilder.new();
        any_b = try any_b.item(alloc, schemaForF64());
        any_b = try any_b.item(alloc, schemaForString());
        let any_schema = any_b.toSchema();
        defer any_schema.deinit(alloc);
        const any_json = try schemaToJson(alloc, any_schema);
        defer alloc.free(any_json);
        expect(std.mem.indexOf(u8, any_json, "\"anyOf\":[") != null);

        const empty_json = try schemaToJson(alloc, empty());
        defer alloc.free(empty_json);
        expect(std.mem.eql(u8, empty_json, "{\"default\":null}"));

        // Set & Map helpers + shortSchemaName + TupleUnit
        let set_s = try schemaForSet(alloc, schemaForString());
        defer set_s.deinit(alloc);
        const set_json = try refOrSchemaToJson(alloc, set_s);
        defer alloc.free(set_json);
        expect(std.mem.indexOf(u8, set_json, "\"uniqueItems\":true") != null);

        let map_s = try schemaForMap(alloc, schemaForI32());
        defer map_s.deinit(alloc);
        const map_json = try refOrSchemaToJson(alloc, map_s);
        defer alloc.free(map_json);
        expect(std.mem.indexOf(u8, map_json, "\"additionalProperties\":") != null);

        expect(std.mem.eql(u8, shortSchemaName("crate::models::Pet<String>"), "Pet"));
        expect(std.mem.eql(u8, TupleUnit.schemaName(), "TupleUnit"));
    }

    // 5. SecurityScheme (ApiKey, Http, OAuth2, OpenIdConnect, MutualTls) & SecurityRequirement
    {
        const bearer = SecurityScheme.fromHttp(
            HttpBuilder.new()
                .scheme(HttpAuthScheme.Bearer)
                .bearerFormat("JWT")
                .description("JWT auth")
                .build()
        );
        const bearer_json = try bearer.toJson(alloc);
        defer alloc.free(bearer_json);
        expect(isValidJson(bearer_json));
        expect(std.mem.indexOf(u8, bearer_json, "\"type\":\"http\"") != null);
        expect(std.mem.indexOf(u8, bearer_json, "\"bearerFormat\":\"JWT\"") != null);

        const api_key = SecurityScheme.fromApiKey(ApiKey.header(ApiKeyValue.withDescription("X-API-Key", "Header key")));
        const ak_json = try api_key.toJson(alloc);
        defer alloc.free(ak_json);
        expect(std.mem.indexOf(u8, ak_json, "\"type\":\"apiKey\"") != null);
        expect(std.mem.indexOf(u8, ak_json, "\"in\":\"header\"") != null);

        const scope_entries: [2]ScopeEntry = [
            ScopeEntry { scope: "read:pets", description: "Read pets" },
            ScopeEntry { scope: "write:pets", description: "Write pets" },
        ];
        const scopes = try Scopes.fromSlice(alloc, scope_entries[0..]);
        const flows: [2]Flow = [
            Flow.fromAuthorizationCode(AuthorizationCode.new("https://auth.example.com/authorize", "https://auth.example.com/token", scopes)),
            Flow.fromDeviceAuthorization(DeviceAuthorization.new("https://auth.example.com/device", "https://auth.example.com/token", Scopes.new())),
        ];
        let oauth2 = try OAuth2.withDescription(alloc, flows[0..], "OAuth2 security");
        oauth2 = oauth2.withMetadataUrl("https://auth.example.com/.well-known/oauth-authorization-server");
        let oauth_scheme = SecurityScheme.fromOAuth2(oauth2);
        defer oauth_scheme.deinit(alloc);
        const oauth_json = try oauth_scheme.toJson(alloc);
        defer alloc.free(oauth_json);
        expect(isValidJson(oauth_json));
        expect(std.mem.indexOf(u8, oauth_json, "\"authorizationCode\":") != null);
        expect(std.mem.indexOf(u8, oauth_json, "\"deviceAuthorization\":") != null);

        const oidc = SecurityScheme.fromOpenIdConnect(OpenIdConnect.new("https://auth.example.com/.well-known/openid-configuration"));
        const oidc_json = try oidc.toJson(alloc);
        defer alloc.free(oidc_json);
        expect(std.mem.indexOf(u8, oidc_json, "\"type\":\"openIdConnect\"") != null);

        const mtls = SecurityScheme.fromMutualTls(MutualTls.new("Client cert required"));
        const mtls_json = try mtls.toJson(alloc);
        defer alloc.free(mtls_json);
        expect(std.mem.indexOf(u8, mtls_json, "\"type\":\"mutualTLS\"") != null);

        const req_scopes: [1][]const u8 = [ "read:pets" ];
        let sec_req = try SecurityRequirement.new(alloc, "oauth2", req_scopes[0..]);
        defer sec_req.deinit(alloc);
        const req_json = try sec_req.toJson(alloc);
        defer alloc.free(req_json);
        expect(std.mem.eql(u8, req_json, "{\"oauth2\":[\"read:pets\"]}"));
    }

    // 6. Header, Example, Encoding, Content, Link, RequestBody, Responses, PathItem, OpenApi, merge & nest
    {
        const ex = ExampleBuilder.new()
            .summary("Sample pet")
            .value(jsonString("Fluffy"))
            .build();
        let hdr_b = HeaderBuilder.new()
            .description("Rate limit remaining")
            .deprecated(Deprecated.False)
            .style(ParameterStyle.Simple)
            .explode(false);
        hdr_b = try hdr_b.addExample(alloc, "default", RefOrExample.fromExample(ex));
        const hdr = hdr_b.build();

        let enc_b = EncodingBuilder.new().contentType("image/png").explode(true);
        enc_b = try enc_b.header(alloc, "X-Rate-Limit", hdr);
        const enc = enc_b.build();

        let content_b = ContentBuilder.new()
            .schema(RefOrSchema.fromRef(try Ref.fromSchemaName(alloc, "Pet")))
            .description("Pet payload");
        content_b = try content_b.encoding(alloc, "avatar", enc);
        const content = content_b.build();

        let link_b = LinkBuilder.new()
            .operationId("getPetById")
            .description("Fetch created pet");
        link_b = try link_b.parameter(alloc, "id", jsonString("$response.body#/id"));
        const link = link_b.build();

        let rb_b = RequestBodyBuilder.new()
            .description("Pet to create")
            .required(Required.True);
        rb_b = try rb_b.content(alloc, "application/json", content);
        const req_body = rb_b.build();

        let resp_b = ResponseBuilder.new().description("Pet created");
        resp_b = try resp_b.jsonSchemaRef(alloc, "Pet");
        resp_b = try resp_b.link(alloc, "GetPet", RefOrLink.fromLink(link));

        let op_b = OperationBuilder.new()
            .operationId("createPet")
            .summary("Create a pet")
            .requestBody(req_body);
        op_b = try op_b.tag(alloc, "pets");
        op_b = try op_b.parameter(alloc, ParameterBuilder.new()
            .name("id")
            .parameterIn(ParameterIn.Path)
            .required(Required.False) // forced to True because ParameterIn.Path
            .schema(schemaForU64())
            .build());
        op_b = try op_b.response(alloc, "201", resp_b.toRefOr());
        op_b = try op_b.response(alloc, "400", RefOrResponse.fromResponse(Response.new("Bad request")));

        let paths_b = PathsBuilder.new();
        paths_b = try paths_b.path(alloc, "/pets/{id}", PathItem.new(HttpMethod.Post, op_b.build()));

        let comp_b = ComponentsBuilder.new();
        comp_b = try comp_b.schema(alloc, "Pet", schemaForString());
        comp_b = try comp_b.securityScheme(
            alloc,
            "bearer_auth",
            RefOrSecurityScheme.fromScheme(SecurityScheme.fromHttp(Http.new(HttpAuthScheme.Bearer)))
        );

        let api_b = OpenApiBuilder.new()
            .openapi(OpenApiVersion.Version31)
            .info(Info.new("Pet API", "1.0.0"))
            .paths(paths_b.build())
            .components(comp_b.build())
            .jsonSchemaDialect("https://spec.openapis.org/oas/3.1/dialect/base");
        api_b = try api_b.server(alloc, Server.new("https://api.example.com"));
        api_b = try api_b.tag(alloc, Tag.new("pets"));
        let api = api_b.build();

        // Test Modify callback
        try applyModifier(alloc, &api, &addApiServerModifier);
        expect(api.servers.items.len == 2);

        // Test nest & nestWithPathComposer
        let sub_paths = try PathsBuilder.new().path(
            alloc,
            "/",
            PathItem.new(HttpMethod.Get, OperationBuilder.new().summary("List users").build())
        );
        let sub_api = OpenApiBuilder.new()
            .info(Info.new("Users", "1.0.0"))
            .paths(sub_paths.build())
            .build();
        let nested = try api.nestWithPathComposer(alloc, "/users", sub_api, &customPathComposer);
        defer nested.deinit(alloc);

        expect(nested.paths.getPathOperation("/pets/{id}", HttpMethod.Post) != null);
        expect(nested.paths.getPathOperation("/users", HttpMethod.Get) != null);

        // Validate compact and pretty JSON output
        const full_json = try nested.toJson(alloc);
        defer alloc.free(full_json);
        expect(isValidJson(full_json));
        expect(std.mem.indexOf(u8, full_json, "\"openapi\":\"3.1.0\"") != null);
        expect(std.mem.indexOf(u8, full_json, "\"/pets/{id}\":") != null);
        expect(std.mem.indexOf(u8, full_json, "\"/users\":") != null);
        expect(std.mem.indexOf(u8, full_json, "\"required\":true") != null);

        const pretty_json = try nested.toPrettyJson(alloc);
        defer alloc.free(pretty_json);
        expect(isValidJson(pretty_json));
        expect(std.mem.indexOf(u8, pretty_json, "\n  \"openapi\": \"3.1.0\"") != null);
    }
}
