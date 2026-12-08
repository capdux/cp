import {
    OasVersion,
    SpecificationExtension,
    getExtension,
    addExtension,
    Server,
    ServerVariable,
    ContactObject,
    LicenseObject,
    InfoObject,
    ExternalDocumentationObject,
    TagObject,
    SchemaOrRef,
    isReferenceObject,
    isSchemaObject,
    PathItemObject,
    OpenApiBuilder,
    getPath,
} from "../../packages/openapi3-ts/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. SpecificationExtension validation & CRUD
    {
        try std.testing.expect(SpecificationExtension.isValidExtension("x-custom"));
        try std.testing.expect(!SpecificationExtension.isValidExtension("custom"));

        let ext = SpecificationExtension.init();
        defer ext.deinit(alloc);
        try ext.addExtension(alloc, "x-rate-limit", "100");
        try ext.addExtension(alloc, "x-owner", "platform");
        try addExtension(*ext, alloc, "x-owner", "core");
        try std.testing.expectEqualStrings("100", (try ext.getExtension("x-rate-limit")).?);
        try std.testing.expectEqualStrings("core", getExtension(ext, "x-owner").?);
        try std.testing.expect(getExtension(ext, "invalid") == null);

        const names = try ext.listExtensions(alloc);
        defer alloc.free(names);
        try std.testing.expectEqual(@as(usize, 2), names.len);
    }

    // 2. Server & ServerVariable
    {
        let srv = Server.init("https://{env}.example.com/v1", "API server");
        defer srv.deinit(alloc);
        const enums: [2][]const u8 = .{ "prod", "staging" };
        try srv.addVariable(alloc, "env", ServerVariable.init("prod", &enums, "Deployment env"));
        try std.testing.expectEqual(@as(usize, 1), srv.variables.items.len);
        try std.testing.expectEqualStrings("prod", srv.variables.items[0].variable.default_value);
    }

    // 3. OpenApiBuilder 3.0 / 3.1 / 3.2 + JSON & YAML export
    {
        try std.testing.expect(OpenApiBuilder.isValidOpenApiVersion("3.0.3"));
        try std.testing.expect(OpenApiBuilder.isValidOpenApiVersion("3.1.0"));
        try std.testing.expect(OpenApiBuilder.isValidOpenApiVersion("3.2.0"));
        try std.testing.expect(!OpenApiBuilder.isValidOpenApiVersion("2.0.0"));
        try std.testing.expect(!OpenApiBuilder.isValidOpenApiVersion("invalid"));

        let builder = OpenApiBuilder.create31();
        defer builder.deinit(alloc);
        * = try builder.addOpenApiVersion("3.1.1");
        * = builder.addTitle("Pet Store").addVersion("1.2.0").addDescription("Pets API");
        * = builder.addContact(ContactObject{ name: "Team", email: "api@example.com" });
        * = builder.addLicense(LicenseObject{ name: "MIT", url: "https://opensource.org/licenses/MIT" });
        * = try builder.addPath(alloc, "/pets", PathItemObject{
            summary: "List pets",
            get_json: "{\"responses\":{\"200\":{\"description\":\"ok\"}}}",
        });
        * = try builder.addPath(alloc, "/pets", PathItemObject{
            post_json: "{\"responses\":{\"201\":{\"description\":\"created\"}}}",
        });
        * = try builder.addWebhook(alloc, "newPet", PathItemObject{
            post_json: "{\"responses\":{\"200\":{\"description\":\"received\"}}}",
        });
        * = try builder.addSchema(alloc, "Pet", "{\"type\":\"object\"}");
        * = try builder.addTag(alloc, TagObject{ name: "pets", description: "Pet operations" });
        * = try builder.addServer(alloc, Server.init("https://api.example.com", "Production"));
        * = builder.addExternalDocs(ExternalDocumentationObject{ url: "https://docs.example.com" });

        const found = getPath(builder.getSpec().paths.items, "/pets");
        try std.testing.expect(found != null);
        try std.testing.expect(found.?.get_json != null);
        try std.testing.expect(found.?.post_json != null);
        try std.testing.expect(getPath(builder.getSpec().paths.items, "x-ext") == null);

        const json_out = try builder.getSpecAsJson(alloc);
        defer alloc.free(json_out);
        try std.testing.expect(std.mem.indexOf(u8, json_out, "\"openapi\":\"3.1.1\"") != null);
        try std.testing.expect(std.mem.indexOf(u8, json_out, "\"Pet Store\"") != null);
        try std.testing.expect(std.mem.indexOf(u8, json_out, "\"webhooks\":{") != null);

        const yaml_out = try builder.getSpecAsYaml(alloc);
        defer alloc.free(yaml_out);
        try std.testing.expect(std.mem.indexOf(u8, yaml_out, "openapi: 3.1.1") != null);
        try std.testing.expect(std.mem.indexOf(u8, yaml_out, "title: Pet Store") != null);
    }

    // 4. isReferenceObject / isSchemaObject
    {
        const ref_obj = SchemaOrRef{ ref: "#/components/schemas/Pet" };
        const sch_obj = SchemaOrRef{ schema_type: "string" };
        try std.testing.expect(isReferenceObject(ref_obj));
        try std.testing.expect(!isSchemaObject(ref_obj));
        try std.testing.expect(isSchemaObject(sch_obj));
        try std.testing.expect(!isReferenceObject(sch_obj));
    }

    std.debug.print("testPkgOpenapi3Ts: PASS\n", .{});
}
