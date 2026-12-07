// cap/test/testPkgProtocolBuffersSchema.cp — Tests for protocol-buffers-schema package
import { test, expect } from "cap:test";
import { parse, stringify, findOption, ParseError } from "protocol-buffers-schema";

const std = @import("std");

test("protocol-buffers-schema: complex proto2 with package, options, nested enum & message", () => {
    const alloc = std.heap.page_allocator;
    const proto =
        \\syntax = "proto2";
        \\package tutorial;
        \\import "other.proto";
        \\
        \\option java_package = "com.mafintosh.generated";
        \\option java_generate_equals_and_hash = true;
        \\option optimize_for = SPEED;
        \\
        \\// Comment line
        \\/* Multi
        \\   line comment */
        \\message Person {
        \\  enum PhoneType {
        \\    option allow_alias = true;
        \\    MOBILE = 0 [some_enum_option = true];
        \\    HOME = 1;
        \\    WORK = 2;
        \\    reserved 9, 10;
        \\  }
        \\  message PhoneNumber {
        \\    required string number = 1;
        \\    optional PhoneType type = 2 [default = HOME];
        \\  }
        \\  required string name = 1;
        \\  required int32 id = 2;
        \\  optional string email = 3;
        \\  repeated PhoneNumber phone = 4;
        \\}
    ;

    let schema = try parse(alloc, proto);
    defer schema.deinit();

    expect(schema.syntax == 2).toBe(true);
    expect(std.mem.eql(u8, schema.package.?, "tutorial")).toBe(true);
    expect(schema.imports.len == 1).toBe(true);
    expect(std.mem.eql(u8, schema.imports[0], "other.proto")).toBe(true);
    expect(schema.options.len == 3).toBe(true);
    expect(schema.messages.len == 1).toBe(true);

    const person = schema.messages[0];
    expect(std.mem.eql(u8, person.name, "Person")).toBe(true);
    expect(person.enums.len == 1).toBe(true);
    expect(person.enums[0].values.len == 3).toBe(true);
    expect(person.messages.len == 1).toBe(true);
    expect(person.fields.len == 4).toBe(true);
    expect(person.fields[0].required).toBe(true);
    expect(person.fields[3].repeated).toBe(true);

    const printed = try stringify(alloc, schema);
    defer alloc.free(printed);
    let reparsed = try parse(alloc, printed);
    defer reparsed.deinit();
    expect(reparsed.syntax == 2).toBe(true);
    expect(reparsed.messages.len == 1).toBe(true);
    expect(reparsed.messages[0].fields.len == 4).toBe(true);
});

test("protocol-buffers-schema: proto3, oneof, map, and service with option maps", () => {
    const alloc = std.heap.page_allocator;
    const proto =
        \\message Sample {
        \\  map<string, int32> scores = 1;
        \\  oneof payload {
        \\    string text = 2;
        \\    int32 code = 3;
        \\  }
        \\  string plain = 4;
        \\}
        \\service HelloService {
        \\  rpc SayHello(Sample) returns (stream Sample) {
        \\    option (google.api.http) = {
        \\      get: "/v1/say-hello"
        \\      additional_bindings {
        \\        post: "/v2/say-hello"
        \\        body: "text"
        \\      }
        \\      additional_bindings {
        \\        get: "/v2/say-hello"
        \\      }
        \\    };
        \\  }
        \\  rpc Bidi(stream Sample) returns (stream Sample);
        \\}
    ;

    let schema = try parse(alloc, proto);
    defer schema.deinit();

    expect(schema.syntax == 3).toBe(true);
    expect(schema.messages.len == 1).toBe(true);
    const m = schema.messages[0];
    expect(m.fields.len == 4).toBe(true);
    expect(std.mem.eql(u8, m.fields[0].field_type, "map")).toBe(true);
    expect(std.mem.eql(u8, m.fields[0].map.?.from, "string")).toBe(true);
    expect(std.mem.eql(u8, m.fields[0].map.?.to, "int32")).toBe(true);
    expect(std.mem.eql(u8, m.fields[1].oneof.?, "payload")).toBe(true);
    expect(std.mem.eql(u8, m.fields[2].oneof.?, "payload")).toBe(true);
    expect(m.fields[3].oneof == null).toBe(true);

    expect(schema.services.len == 1).toBe(true);
    const svc = schema.services[0];
    expect(svc.methods.len == 2).toBe(true);
    expect(svc.methods[0].client_streaming).toBe(false);
    expect(svc.methods[0].server_streaming).toBe(true);
    expect(findOption(svc.methods[0].options, "google.api.http") != null).toBe(true);
    expect(svc.methods[1].client_streaming).toBe(true);
    expect(svc.methods[1].server_streaming).toBe(true);

    const printed = try stringify(alloc, schema);
    defer alloc.free(printed);
    let reparsed = try parse(alloc, printed);
    defer reparsed.deinit();
    expect(reparsed.services.len == 1).toBe(true);
    expect(reparsed.services[0].methods.len == 2).toBe(true);
});

test("protocol-buffers-schema: extend propagation and packed validation", () => {
    const alloc = std.heap.page_allocator;
    const extProto =
        \\message Foo {
        \\  optional int32 a = 1;
        \\  extensions 100 to 199;
        \\}
        \\extend Foo {
        \\  optional string bar = 126;
        \\}
    ;
    let s1 = try parse(alloc, extProto);
    defer s1.deinit();
    expect(s1.messages[0].fields.len == 2).toBe(true);
    expect(std.mem.eql(u8, s1.messages[0].fields[1].name, "bar")).toBe(true);
    expect(s1.messages[0].fields[1].tag == 126).toBe(true);

    const badPacked =
        \\message Bad {
        \\  repeated string names = 1 [packed = true];
        \\}
    ;
    let failed = false;
    * = parse(alloc, badPacked) catch { failed = true; };
    expect(failed).toBe(true);

    const goodPacked =
        \\message Good {
        \\  enum Kind { A = 0; B = 1; }
        \\  repeated Kind kinds = 1 [packed = true];
        \\  repeated int32 nums = 2 [packed = true];
        \\}
    ;
    let s2 = try parse(alloc, goodPacked);
    defer s2.deinit();
    expect(s2.messages[0].fields.len == 2).toBe(true);
});
