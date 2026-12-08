import {
    TransformationType,
    ExclusionStrategy,
    ClassTransformOptions,
    ExposeOptions,
    ExcludeOptions,
    TransformOptions,
    DiscriminatorSubType,
    TypeDiscriminator,
    TypeOptions,
    ValueKind,
    Value,
    MetadataStorage,
    Expose,
    Exclude,
    Type,
    Transform,
    ClassTransformer,
    instanceToPlain,
    plainToInstance,
    instanceToInstance,
    serialize,
    deserialize,
    deserializeArray,
} from "../../packages/class-transformer/src/index.cp";
const std = @import("std");

fn upperCaseTransform(allocator: std.mem.Allocator, val: *const Value, _: []const u8, _: TransformationType): !Value {
    if (val.kind != .String) return try val.clone(allocator);
    let out = try allocator.alloc(u8, val.str_val.len);
    let i: usize = 0;
    while (i < val.str_val.len) {
        const c = val.str_val[i];
        out[i] = if (c >= 'a' && c <= 'z') (c - 32) else c;
        i += 1;
    }
    return Value{ kind: .String, str_val: out };
}

fn main(): !void {
    const allocator = std.heap.page_allocator;

    let storage = MetadataStorage{};
    defer storage.deinit(allocator);

    // Register User metadata:
    // @Expose({ name: "user_id" }) id
    // @Exclude() password
    // @Expose({ groups: ["admin"] }) role
    // @Expose({ since: 2.0, until: 3.0 }) v2Field
    // @Type("number") age (for implicit conversion)
    // @Transform(upperCaseTransform) code
    // @Type("Address") address (nested class)
    try Expose(&storage, allocator, "User", "id", ExposeOptions{ name: "user_id" });
    try Exclude(&storage, allocator, "User", "password", ExcludeOptions{});
    const admin_groups: [1][]const u8 = ["admin"];
    try Expose(&storage, allocator, "User", "role", ExposeOptions{ groups: &admin_groups });
    try Expose(&storage, allocator, "User", "v2Field", ExposeOptions{ since: 2.0, until: 3.0 });
    try Type(&storage, allocator, "User", "age", TypeOptions{ target_type: "number" });
    try Transform(&storage, allocator, "User", "code", upperCaseTransform, TransformOptions{});
    try Type(&storage, allocator, "User", "address", TypeOptions{ target_type: "Address" });

    // Address class with @Exclude() on internalNote
    try Exclude(&storage, allocator, "Address", "internalNote", ExcludeOptions{});
    try Expose(&storage, allocator, "Address", "city", ExposeOptions{});

    // 1. deserialize JSON -> User instance (custom name, exclude password, implicit conversion, @Transform, nested @Type)
    const raw_json = "{\"user_id\":42,\"password\":\"secret\",\"role\":\"superadmin\",\"v2Field\":\"ok\",\"age\":\"28\",\"code\":\"abc\",\"_hidden\":1,\"address\":{\"city\":\"NYC\",\"internalNote\":\"skip\"}}";
    const prefixes: [1][]const u8 = ["_"];
    const opts_admin = ClassTransformOptions{
        exclude_prefixes: &prefixes,
        groups: &admin_groups,
        version: 2.5,
        enable_implicit_conversion: true,
    };

    let user = try deserialize(allocator, &storage, "User", raw_json, opts_admin);
    defer user.deinit(allocator);

    try std.testing.expectEqualStrings("User", user.class_name.?);
    try std.testing.expectEqual(@as(i64, 42), user.getProp("id").?.int_val);
    try std.testing.expect(!user.hasProp("password"));
    try std.testing.expect(!user.hasProp("_hidden"));
    try std.testing.expectEqualStrings("superadmin", user.getProp("role").?.str_val);
    try std.testing.expectEqualStrings("ok", user.getProp("v2Field").?.str_val);
    try std.testing.expectEqual(ValueKind.Int, user.getProp("age").?.kind);
    try std.testing.expectEqual(@as(i64, 28), user.getProp("age").?.int_val);
    try std.testing.expectEqualStrings("ABC", user.getProp("code").?.str_val);

    let addr = user.getProp("address").?.*;
    try std.testing.expectEqualStrings("Address", addr.class_name.?);
    try std.testing.expectEqualStrings("NYC", addr.getProp("city").?.str_val);
    try std.testing.expect(!addr.hasProp("internalNote"));

    // 2. Group & Version filtering (non-admin + v1.0 drops role & v2Field)
    const user_groups: [1][]const u8 = ["user"];
    let user_v1 = try deserialize(allocator, &storage, "User", raw_json, ClassTransformOptions{
        groups: &user_groups,
        version: 1.0,
    });
    defer user_v1.deinit(allocator);
    try std.testing.expect(!user_v1.hasProp("role"));
    try std.testing.expect(!user_v1.hasProp("v2Field"));

    // 3. instanceToPlain & serialize (renames id -> user_id, strips class_name)
    let plain = try instanceToPlain(allocator, &storage, &user, opts_admin);
    defer plain.deinit(allocator);
    try std.testing.expect(plain.class_name == null);
    try std.testing.expectEqual(@as(i64, 42), plain.getProp("user_id").?.int_val);

    const out_json = try serialize(allocator, &storage, &user, opts_admin);
    defer allocator.free(out_json);
    try std.testing.expect(std.mem.indexOf(u8, out_json, "\"user_id\":42") != null);
    try std.testing.expect(std.mem.indexOf(u8, out_json, "\"city\":\"NYC\"") != null);

    // 4. Polymorphic discriminator @Type
    const sub_types: [2]DiscriminatorSubType = [
        DiscriminatorSubType{ value: "Photo", name: "photo" },
        DiscriminatorSubType{ value: "Video", name: "video" },
    ];
    try Type(&storage, allocator, "Post", "media", TypeOptions{
        target_type: "Media",
        discriminator: TypeDiscriminator{
            property: "__type",
            sub_types: &sub_types,
            keep_discriminator_property: false,
        },
    });
    let post = try deserialize(allocator, &storage, "Post", "{\"media\":{\"__type\":\"photo\",\"url\":\"a.png\"}}", ClassTransformOptions{});
    defer post.deinit(allocator);
    let media = post.getProp("media").?.*;
    try std.testing.expectEqualStrings("Photo", media.class_name.?);
    try std.testing.expect(!media.hasProp("__type"));
    try std.testing.expectEqualStrings("a.png", media.getProp("url").?.str_val);

    // 5. deserializeArray & instanceToInstance + excludeAll strategy
    try Exclude(&storage, allocator, "StrictModel", null, ExcludeOptions{});
    try Expose(&storage, allocator, "StrictModel", "ok", ExposeOptions{});
    let arr = try deserializeArray(allocator, &storage, "StrictModel", "[{\"ok\":1,\"drop\":2},{\"ok\":3,\"drop\":4}]", ClassTransformOptions{});
    defer arr.deinit(allocator);
    try std.testing.expectEqual(@as(usize, 2), arr.array_items.items.len);
    try std.testing.expect(arr.array_items.items[0].hasProp("ok"));
    try std.testing.expect(!arr.array_items.items[0].hasProp("drop"));

    let cloned = try instanceToInstance(allocator, &storage, &user, opts_admin);
    defer cloned.deinit(allocator);
    try std.testing.expectEqualStrings("User", cloned.class_name.?);

    const ct = ClassTransformer.init(&storage);
    let p2i = try ct.plainToInstance(allocator, "StrictModel", &plain, ClassTransformOptions{ strategy: ExclusionStrategy.excludeAll });
    defer p2i.deinit(allocator);
    * = plainToInstance;

    std.debug.print("PASS testPkgClassTransformer\n", .{});
}
