// class-transformer/src/transformer.cp — ClassTransformer high-level API & top-level helpers
const std = @import("std");
import {
    TransformationType,
    ClassTransformOptions,
    Value,
} from "./types.cp";
import { MetadataStorage } from "./metadata.cp";
import { TransformOperationExecutor } from "./executor.cp";

pub struct ClassTransformer {
    pub storage: *const MetadataStorage,

    pub static fn init(storage: *const MetadataStorage): ClassTransformer {
        return ClassTransformer{ storage: storage };
    }

    pub fn instanceToPlain(allocator: std.mem.Allocator, object: *const Value, options: ClassTransformOptions): !Value {
        const exec = TransformOperationExecutor.init(.CLASS_TO_PLAIN, options, _.storage);
        return try exec.transform(allocator, null, object, object.class_name, 0);
    }

    pub fn classToPlain(allocator: std.mem.Allocator, object: *const Value, options: ClassTransformOptions): !Value {
        return try _.instanceToPlain(allocator, object, options);
    }

    pub fn classToPlainFromExist(
        allocator: std.mem.Allocator,
        object: *const Value,
        plain_object: *const Value,
        options: ClassTransformOptions,
    ): !Value {
        const exec = TransformOperationExecutor.init(.CLASS_TO_PLAIN, options, _.storage);
        return try exec.transform(allocator, plain_object, object, object.class_name, 0);
    }

    pub fn plainToInstance(
        allocator: std.mem.Allocator,
        cls_name: []const u8,
        plain: *const Value,
        options: ClassTransformOptions,
    ): !Value {
        const exec = TransformOperationExecutor.init(.PLAIN_TO_CLASS, options, _.storage);
        return try exec.transform(allocator, null, plain, cls_name, 0);
    }

    pub fn plainToClass(
        allocator: std.mem.Allocator,
        cls_name: []const u8,
        plain: *const Value,
        options: ClassTransformOptions,
    ): !Value {
        return try _.plainToInstance(allocator, cls_name, plain, options);
    }

    pub fn plainToClassFromExist(
        allocator: std.mem.Allocator,
        cls_object: *const Value,
        plain: *const Value,
        options: ClassTransformOptions,
    ): !Value {
        const exec = TransformOperationExecutor.init(.PLAIN_TO_CLASS, options, _.storage);
        return try exec.transform(allocator, cls_object, plain, cls_object.class_name, 0);
    }

    pub fn instanceToInstance(allocator: std.mem.Allocator, object: *const Value, options: ClassTransformOptions): !Value {
        const exec = TransformOperationExecutor.init(.CLASS_TO_CLASS, options, _.storage);
        return try exec.transform(allocator, null, object, object.class_name, 0);
    }

    pub fn classToClassFromExist(
        allocator: std.mem.Allocator,
        object: *const Value,
        from_object: *const Value,
        options: ClassTransformOptions,
    ): !Value {
        const exec = TransformOperationExecutor.init(.CLASS_TO_CLASS, options, _.storage);
        return try exec.transform(allocator, from_object, object, object.class_name, 0);
    }

    pub fn serialize(allocator: std.mem.Allocator, object: *const Value, options: ClassTransformOptions): ![]u8 {
        let plain = try _.instanceToPlain(allocator, object, options);
        defer plain.deinit(allocator);
        return try plain.toJson(allocator);
    }

    pub fn deserialize(
        allocator: std.mem.Allocator,
        cls_name: []const u8,
        json_text: []const u8,
        options: ClassTransformOptions,
    ): !Value {
        let parsed = try Value.parseJson(allocator, json_text);
        defer parsed.deinit(allocator);
        return try _.plainToInstance(allocator, cls_name, &parsed, options);
    }

    pub fn deserializeArray(
        allocator: std.mem.Allocator,
        cls_name: []const u8,
        json_text: []const u8,
        options: ClassTransformOptions,
    ): !Value {
        let parsed = try Value.parseJson(allocator, json_text);
        defer parsed.deinit(allocator);
        if (parsed.kind != .Array) return error.TypeMismatch;
        return try _.plainToInstance(allocator, cls_name, &parsed, options);
    }
}

pub fn instanceToPlain(allocator: std.mem.Allocator, storage: *const MetadataStorage, object: *const Value, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).instanceToPlain(allocator, object, options);
}

pub fn classToPlain(allocator: std.mem.Allocator, storage: *const MetadataStorage, object: *const Value, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).classToPlain(allocator, object, options);
}

pub fn plainToInstance(allocator: std.mem.Allocator, storage: *const MetadataStorage, cls_name: []const u8, plain: *const Value, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).plainToInstance(allocator, cls_name, plain, options);
}

pub fn plainToClass(allocator: std.mem.Allocator, storage: *const MetadataStorage, cls_name: []const u8, plain: *const Value, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).plainToClass(allocator, cls_name, plain, options);
}

pub fn instanceToInstance(allocator: std.mem.Allocator, storage: *const MetadataStorage, object: *const Value, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).instanceToInstance(allocator, object, options);
}

pub fn serialize(allocator: std.mem.Allocator, storage: *const MetadataStorage, object: *const Value, options: ClassTransformOptions): ![]u8 {
    return try ClassTransformer.init(storage).serialize(allocator, object, options);
}

pub fn deserialize(allocator: std.mem.Allocator, storage: *const MetadataStorage, cls_name: []const u8, json_text: []const u8, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).deserialize(allocator, cls_name, json_text, options);
}

pub fn deserializeArray(allocator: std.mem.Allocator, storage: *const MetadataStorage, cls_name: []const u8, json_text: []const u8, options: ClassTransformOptions): !Value {
    return try ClassTransformer.init(storage).deserializeArray(allocator, cls_name, json_text, options);
}
