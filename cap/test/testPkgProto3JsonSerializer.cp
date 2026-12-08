import {
    Proto3Error,
    JsonKind,
    JsonField,
    JsonValue,
    ProtoFieldKind,
    EnumEntry,
    ProtoEnumType,
    ProtoFieldDesc,
    ProtoMessageType,
    ProtoValKind,
    ProtoFieldVal,
    ProtoValue,
    ToProto3JsonOptions,
    ProtoDuration,
    ProtoTimestamp,
    ProtoTypeRegistry,
    bytesToProto3JSON,
    bytesFromProto3JSON,
    googleProtobufDurationToProto3JSON,
    googleProtobufDurationFromProto3JSON,
    googleProtobufTimestampToProto3JSON,
    googleProtobufTimestampFromProto3JSON,
    googleProtobufFieldMaskToProto3JSON,
    googleProtobufFieldMaskFromProto3JSON,
    googleProtobufValueToProto3JSON,
    googleProtobufValueFromProto3JSON,
    wrapperToProto3JSON,
    wrapperFromProto3JSON,
    toProto3JSON,
    fromProto3JSON,
} from "../../packages/proto3-json-serializer/src/index.cp";
const std = @import("std");

fn main(): !void {
    const alloc = std.heap.page_allocator;

    // 1. Bytes <-> base64 roundtrip
    const b64 = try bytesToProto3JSON(alloc, "hello proto3");
    try std.testing.expectEqualStrings("aGVsbG8gcHJvdG8z", b64);
    const decoded = try bytesFromProto3JSON(alloc, b64);
    try std.testing.expectEqualStrings("hello proto3", decoded);

    // 2. Duration <-> proto3 JSON
    const d1 = try googleProtobufDurationToProto3JSON(alloc, ProtoDuration{ .seconds = 3, .nanos = 500_000_000 });
    try std.testing.expectEqualStrings("3.500s", d1);
    const d2 = try googleProtobufDurationToProto3JSON(alloc, ProtoDuration{ .seconds = -1, .nanos = -250_000 });
    try std.testing.expectEqualStrings("-1.000250s", d2);
    const parsed_d = try googleProtobufDurationFromProto3JSON("12.000000007s");
    try std.testing.expectEqual(@as(i64, 12), parsed_d.seconds);
    try std.testing.expectEqual(@as(i32, 7), parsed_d.nanos);
    try std.testing.expectError(Proto3Error.InvalidDuration, googleProtobufDurationFromProto3JSON("12ms"));

    // 3. Timestamp <-> RFC 3339 proto3 JSON
    const ts_str = try googleProtobufTimestampToProto3JSON(alloc, ProtoTimestamp{ .seconds = 0, .nanos = 123_000_000 });
    try std.testing.expectEqualStrings("1970-01-01T00:00:00.123Z", ts_str);
    const ts_parsed = try googleProtobufTimestampFromProto3JSON("2026-12-08T03:45:10.000005Z");
    try std.testing.expectEqual(@as(i32, 5000), ts_parsed.nanos);
    const ts_rt = try googleProtobufTimestampToProto3JSON(alloc, ts_parsed);
    try std.testing.expectEqualStrings("2026-12-08T03:45:10.000005Z", ts_rt);

    // 4. FieldMask
    const fm_paths: [2][]const u8 = ["user.name", "user.email"];
    const fm_str = try googleProtobufFieldMaskToProto3JSON(alloc, &fm_paths);
    try std.testing.expectEqualStrings("user.name,user.email", fm_str);
    const fm_back = try googleProtobufFieldMaskFromProto3JSON(alloc, fm_str);
    try std.testing.expectEqual(@as(usize, 2), fm_back.len);
    try std.testing.expectEqualStrings("user.email", fm_back[1]);

    // 5. google.protobuf.Value roundtrip
    const jv_in = JsonValue.strVal("cp-lang");
    const pv_val = try googleProtobufValueFromProto3JSON(alloc, jv_in);
    const jv_out = try googleProtobufValueToProto3JSON(alloc, pv_val);
    try std.testing.expectEqual(JsonKind.string_val, jv_out.kind);
    try std.testing.expectEqualStrings("cp-lang", jv_out.str_v);

    // 6. Wrappers (BytesValue + Int64Value)
    const wb_proto = try wrapperFromProto3JSON(alloc, ".google.protobuf.BytesValue", JsonValue.strVal("aGk="));
    const wb_json = try wrapperToProto3JSON(alloc, wb_proto);
    try std.testing.expectEqualStrings("aGk=", wb_json.str_v);

    // 7. Full message toProto3JSON + fromProto3JSON (enums, int64->string, bytes, repeated)
    const status_entries: [2]EnumEntry = [
        EnumEntry{ .name = "UNKNOWN", .id = 0 },
        EnumEntry{ .name = "ACTIVE", .id = 1 },
    ];
    const status_enum = ProtoEnumType{ .full_name = ".demo.Status", .entries = &status_entries };
    const user_fields: [4]ProtoFieldDesc = [
        ProtoFieldDesc{ .name = "name", .kind = ProtoFieldKind.string_t },
        ProtoFieldDesc{ .name = "id", .kind = ProtoFieldKind.int64_t },
        ProtoFieldDesc{ .name = "status", .kind = ProtoFieldKind.enum_t, .enum_type = &status_enum },
        ProtoFieldDesc{ .name = "tags", .kind = ProtoFieldKind.string_t, .repeated = true },
    ];
    const user_type = ProtoMessageType{ .full_name = ".demo.User", .fields = &user_fields };

    let reg = ProtoTypeRegistry.init(alloc);
    defer reg.deinit();
    try reg.register(&user_type);

    let tags_arr: [2]ProtoValue = [ProtoValue.strVal("ai"), ProtoValue.strVal("cp")];
    let msg_fields: [4]ProtoFieldVal = [
        ProtoFieldVal{ .key = "name", .value = ProtoValue.strVal("Ada") },
        ProtoFieldVal{ .key = "id", .value = ProtoValue.int64Val(9007199254740993) },
        ProtoFieldVal{ .key = "status", .value = ProtoValue.enumNumVal(1) },
        ProtoFieldVal{ .key = "tags", .value = ProtoValue.listVal(&tags_arr) },
    ];
    const user_msg = ProtoValue.messageVal(".demo.User", &msg_fields);

    const j_str_enum = try toProto3JSON(alloc, &reg, user_msg, ToProto3JsonOptions{});
    try std.testing.expectEqualStrings("Ada", j_str_enum.get("name").?.str_v);
    try std.testing.expectEqualStrings("9007199254740993", j_str_enum.get("id").?.str_v);
    try std.testing.expectEqualStrings("ACTIVE", j_str_enum.get("status").?.str_v);
    try std.testing.expectEqual(@as(usize, 2), j_str_enum.get("tags").?.arr_v.len);

    const j_num_enum = try toProto3JSON(alloc, &reg, user_msg, ToProto3JsonOptions{ .numeric_enums = true });
    try std.testing.expectEqual(@as(f64, 1.0), j_num_enum.get("status").?.num_v);

    // 8. Any with regular message (@type injection) & roundtrip
    let any_fields: [2]ProtoFieldVal = [
        ProtoFieldVal{ .key = "type_url", .value = ProtoValue.strVal("type.googleapis.com/demo.User") },
        ProtoFieldVal{ .key = "value", .value = user_msg },
    ];
    const any_msg = ProtoValue.messageVal(".google.protobuf.Any", &any_fields);
    const any_json = try toProto3JSON(alloc, &reg, any_msg, ToProto3JsonOptions{});
    try std.testing.expectEqualStrings("type.googleapis.com/demo.User", any_json.get("@type").?.str_v);
    try std.testing.expectEqualStrings("Ada", any_json.get("name").?.str_v);

    const decoded_user = try fromProto3JSON(alloc, &reg, &user_type, j_str_enum);
    try std.testing.expectEqualStrings("Ada", decoded_user.getField("name").?.str_v);
    try std.testing.expectEqual(@as(i64, 9007199254740993), decoded_user.getField("id").?.int64_v);
    try std.testing.expectEqualStrings("ACTIVE", decoded_user.getField("status").?.str_v);
}
