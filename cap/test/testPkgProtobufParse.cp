// cap/test/testPkgProtobufParse.cp — Comprehensive tests for protobuf-parse package
const std = @import("std");
import { test, expect } from "cap:test";
import {
    camelCase,
    jsonName,
    snakeCase,
    isValidIdent,
    mapEntryMessageName,
    syntheticOneofName,
    ProtobufIdent,
    ProtobufAbsPath,
    ProtobufRelPath,
    ProtobufPath,
    ProtoPath,
    stripIncludePrefix,
    StrLit,
    Tokenizer,
    TokenKind,
    Syntax,
    Rule,
    ImportVis,
    FieldDescriptorType,
    FieldDescriptorLabel,
    OptimizeMode,
    IdempotencyLevel,
    parseProtoFile,
    parseSingleProto,
    parseAndTypecheckSources,
    parseDependencies,
    Parser,
    ProtoSource,
} from "protobuf-parse";

test("protobuf-parse: case conversion and path utilities", () => {
    const allocator = std.testing.allocator;

    const cc = camelCase(allocator, "foo_barBaz_QuxQUUX") catch unreachable;
    defer allocator.free(cc);
    expect(std.mem.eql(u8, cc, "FooBarBazQuxQUUX")).toBe(true);

    const jn = jsonName(allocator, "user_first_name") catch unreachable;
    defer allocator.free(jn);
    expect(std.mem.eql(u8, jn, "userFirstName")).toBe(true);

    const sc = snakeCase(allocator, "FooBarBaz") catch unreachable;
    defer allocator.free(sc);
    expect(std.mem.eql(u8, sc, "foo_bar_baz")).toBe(true);

    const me = mapEntryMessageName(allocator, "metadata_tags") catch unreachable;
    defer allocator.free(me);
    expect(std.mem.eql(u8, me, "MetadataTagsEntry")).toBe(true);

    const so = syntheticOneofName(allocator, "nickname") catch unreachable;
    defer allocator.free(so);
    expect(std.mem.eql(u8, so, "_nickname")).toBe(true);

    expect(isValidIdent("valid_name_123")).toBe(true);
    expect(isValidIdent("123bad")).toBe(false);

    let abs = ProtobufAbsPath.fromPackage(allocator, "acme.v1") catch unreachable;
    defer abs.deinit(allocator);
    expect(abs.eqlStr(".acme.v1")).toBe(true);
    abs.pushSimple(allocator, "User") catch unreachable;
    expect(abs.eqlStr(".acme.v1.User")).toBe(true);
    expect(std.mem.eql(u8, abs.lastIdent().?, "User")).toBe(true);
    expect(abs.pop(allocator) catch unreachable).toBe(true);
    expect(abs.eqlStr(".acme.v1")).toBe(true);

    let rel = ProtobufRelPath.fromSlice(allocator, "a.b.c") catch unreachable;
    defer rel.deinit(allocator);
    expect(rel.componentCount() == 3).toBe(true);
    const sp = rel.splitFirstComp().?;
    expect(std.mem.eql(u8, sp.first, "a")).toBe(true);
    expect(std.mem.eql(u8, sp.rem, "b.c")).toBe(true);

    let pp = (stripIncludePrefix(allocator, "/repo/protos/api/v1/user.proto", "/repo/protos/") catch unreachable).?;
    defer pp.deinit(allocator);
    expect(std.mem.eql(u8, pp.asStr(), "api/v1/user.proto")).toBe(true);
    expect(std.mem.eql(u8, pp.fileStem(), "user")).toBe(true);
});

test("protobuf-parse: lexer string escapes, numbers, and comments", () => {
    const allocator = std.testing.allocator;

    let lit = StrLit.fromEscaped(allocator, "hello\\n\\x41\\u0042\\103") catch unreachable;
    defer lit.deinit(allocator);
    const dec_str = lit.decodeUtf8(allocator) catch unreachable;
    defer allocator.free(dec_str);
    expect(std.mem.eql(u8, dec_str, "hello\nABC")).toBe(true);

    let tok = Tokenizer.init("// line comment\n/* block */ 0x1A 010 3.14e2 \"ab\" 'cd'");
    const t1 = tok.next() catch unreachable;
    expect(t1.kind == TokenKind.IntLit and t1.int_val == 26).toBe(true);
    const t2 = tok.next() catch unreachable;
    expect(t2.kind == TokenKind.IntLit and t2.int_val == 8).toBe(true);
    const t3 = tok.next() catch unreachable;
    expect(t3.kind == TokenKind.FloatLit and t3.float_val > 313.9 and t3.float_val < 314.1).toBe(true);
    const s = tok.nextStrLitDecoded(allocator) catch unreachable;
    defer allocator.free(s);
    expect(std.mem.eql(u8, s, "abcd")).toBe(true);
});

test("protobuf-parse: parse and typecheck proto3 with maps, oneofs, optional, enums, services", () => {
    const allocator = std.testing.allocator;
    const proto_src =
        \\syntax = "proto3";
        \\package acme.billing.v1;
        \\
        \\import public "common/types.proto";
        \\option java_package = "com.acme.billing";
        \\option optimize_for = SPEED;
        \\
        \\enum Currency {
        \\  CURRENCY_UNSPECIFIED = 0;
        \\  USD = 1;
        \\  EUR = 2 [deprecated = true];
        \\}
        \\
        \\message Invoice {
        \\  string invoice_id = 1;
        \\  optional string note = 2;
        \\  Currency currency = 3;
        \\  map<string, int64> line_items = 4;
        \\  oneof payment {
        \\    string card_token = 5;
        \\    string bank_iban = 6;
        \\  }
        \\  reserved 100 to 110, 200;
        \\  reserved "legacy_code";
        \\  message LineItem {
        \\    string sku = 1;
        \\    int32 qty = 2;
        \\  }
        \\  repeated LineItem items = 7;
        \\}
        \\
        \\message GetInvoiceRequest { string id = 1; }
        \\
        \\service BillingService {
        \\  rpc GetInvoice(GetInvoiceRequest) returns (Invoice) {
        \\    option idempotency_level = NO_SIDE_EFFECTS;
        \\  }
        \\  rpc StreamInvoices(GetInvoiceRequest) returns (stream Invoice);
        \\}
    ;

    let fdp = parseSingleProto(allocator, "acme/billing/v1/invoice.proto", proto_src) catch unreachable;
    defer fdp.deinit(allocator);

    expect(std.mem.eql(u8, fdp.name, "acme/billing/v1/invoice.proto")).toBe(true);
    expect(std.mem.eql(u8, fdp.package.?, "acme.billing.v1")).toBe(true);
    expect(std.mem.eql(u8, fdp.syntax.?, "proto3")).toBe(true);
    expect(fdp.dependency.items.len == 1).toBe(true);
    expect(fdp.public_dependency.items.len == 1 and fdp.public_dependency.items[0] == 0).toBe(true);
    expect(std.mem.eql(u8, fdp.options.java_package.?, "com.acme.billing")).toBe(true);
    expect(fdp.options.optimize_for.? == OptimizeMode.Speed).toBe(true);

    const inv = fdp.messageByName("Invoice").?;
    expect(inv.oneof_decl.items.len == 2).toBe(true); // _note synthetic + payment
    expect(std.mem.eql(u8, inv.oneof_decl.items[0].name, "_note")).toBe(true);
    expect(std.mem.eql(u8, inv.oneof_decl.items[1].name, "payment")).toBe(true);

    const note_f = inv.fieldByName("note").?;
    expect(note_f.proto3_optional).toBe(true);
    expect(note_f.oneof_index.? == 0).toBe(true);

    const curr_f = inv.fieldByName("currency").?;
    expect(curr_f.typ == FieldDescriptorType.TypeEnum).toBe(true);
    expect(std.mem.eql(u8, curr_f.type_name.?, ".acme.billing.v1.Currency")).toBe(true);

    const map_f = inv.fieldByName("line_items").?;
    expect(map_f.label == FieldDescriptorLabel.LabelRepeated).toBe(true);
    expect(std.mem.eql(u8, map_f.type_name.?, ".acme.billing.v1.Invoice.LineItemsEntry")).toBe(true);
    const map_entry = inv.nestedTypeByName("LineItemsEntry").?;
    expect(map_entry.options.map_entry.?).toBe(true);

    const items_f = inv.fieldByName("items").?;
    expect(std.mem.eql(u8, items_f.type_name.?, ".acme.billing.v1.Invoice.LineItem")).toBe(true);

    const svc = fdp.serviceByName("BillingService").?;
    expect(svc.method.items.len == 2).toBe(true);
    expect(std.mem.eql(u8, svc.method.items[0].input_type, ".acme.billing.v1.GetInvoiceRequest")).toBe(true);
    expect(std.mem.eql(u8, svc.method.items[0].output_type, ".acme.billing.v1.Invoice")).toBe(true);
    expect(svc.method.items[0].options.idempotency_level.? == IdempotencyLevel.NoSideEffects).toBe(true);
    expect(svc.method.items[1].server_streaming).toBe(true);
    expect(svc.method.items[1].client_streaming).toBe(false);
});

test("protobuf-parse: cross-file imports, proto2 extensions, groups, and defaults", () => {
    const allocator = std.testing.allocator;

    const common_proto =
        \\syntax = "proto2";
        \\package common;
        \\message Timestamp {
        \\  required int64 seconds = 1 [default = 0];
        \\  optional int32 nanos = 2 [default = 0];
        \\  extensions 100 to max;
        \\}
    ;

    const app_proto =
        \\syntax = "proto2";
        \\package app;
        \\import "common.proto";
        \\
        \\extend common.Timestamp {
        \\  optional string tz = 100 [default = "UTC"];
        \\}
        \\
        \\message Event {
        \\  required common.Timestamp at = 1;
        \\  optional group Meta = 2 {
        \\    optional string source = 3;
        \\  }
        \\}
    ;

    let parser = Parser.init(allocator);
    defer parser.deinit();
    * = parser.pure();
    * = parser.addSource("common.proto", common_proto) catch unreachable;
    * = parser.addSource("app.proto", app_proto) catch unreachable;

    let fds = parser.fileDescriptorSetInMemory() catch unreachable;
    defer fds.deinit(allocator);

    expect(fds.file.items.len == 2).toBe(true);
    const app_fd = fds.fileByName("app.proto").?;
    expect(app_fd.extension.items.len == 1).toBe(true);
    expect(std.mem.eql(u8, app_fd.extension.items[0].extendee.?, ".common.Timestamp")).toBe(true);
    expect(std.mem.eql(u8, app_fd.extension.items[0].default_value.?, "UTC")).toBe(true);

    const ev = app_fd.messageByName("Event").?;
    const at_f = ev.fieldByName("at").?;
    expect(at_f.label == FieldDescriptorLabel.LabelRequired).toBe(true);
    expect(std.mem.eql(u8, at_f.type_name.?, ".common.Timestamp")).toBe(true);
    const meta_f = ev.fieldByName("meta").?;
    expect(meta_f.typ == FieldDescriptorType.TypeGroup).toBe(true);

    let deps = parseDependencies(allocator, app_proto) catch unreachable;
    defer {
        for (*d of deps.items) d.deinit(allocator);
        deps.deinit(allocator);
    }
    expect(deps.items.len == 1).toBe(true);
    expect(std.mem.eql(u8, deps.items[0].asStr(), "common.proto")).toBe(true);
});
