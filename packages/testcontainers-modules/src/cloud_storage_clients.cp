// Cloud emulator CLI helpers, S3/MinIO bucket policies, and GCP emulator env var export helpers.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import { ExecCommand } from "../../testcontainers/src/index.cp";
import { GcloudEmulatorKind } from "./cloud_emulators.cp";

/// LocalStack `awslocal` exec helpers for provisioning S3 buckets, SQS queues, and SNS topics.
pub struct LocalStackAdmin {
    pub static fn createS3BucketExec(alloc: std.mem.Allocator, bucket: []const u8): ExecCommand! {
        let uri = OwnedBytes.init(alloc);
        uri.appendFmt("s3://{s}", .{bucket})?;
        const argv: [4][]const u8 = ["awslocal", "s3", "mb", uri.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createSqsQueueExec(alloc: std.mem.Allocator, queue_name: []const u8): ExecCommand! {
        const argv: [5][]const u8 = ["awslocal", "sqs", "create-queue", "--queue-name", queue_name];
        return ExecCommand.init(alloc, &argv);
    }

    pub static fn createSnsTopicExec(alloc: std.mem.Allocator, topic_name: []const u8): ExecCommand! {
        const argv: [5][]const u8 = ["awslocal", "sns", "create-topic", "--name", topic_name];
        return ExecCommand.init(alloc, &argv);
    }
}

/// MinIO & RustFS S3 bucket policy JSON and endpoint helpers.
pub struct MinioS3Admin {
    pub static fn s3EndpointUrl(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, port });
    }

    pub static fn publicReadBucketPolicyJson(alloc: std.mem.Allocator, bucket: []const u8): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "{{\"Version\":\"2012-10-17\",\"Statement\":[{{\"Effect\":\"Allow\",\"Principal\":{{\"AWS\":[\"*\"]}},\"Action\":[\"s3:GetObject\"],\"Resource\":[\"arn:aws:s3:::{s}/*\"]}}]}}",
            .{bucket},
        );
    }

    pub static fn mcMakeBucketExec(alloc: std.mem.Allocator, alias: []const u8, bucket: []const u8): ExecCommand! {
        let target = OwnedBytes.init(alloc);
        target.appendFmt("{s}/{s}", .{ alias, bucket })?;
        const argv: [3][]const u8 = ["mc", "mb", target.asSlice()];
        return ExecCommand.init(alloc, &argv);
    }
}

/// Google Cloud SDK Emulator environment variable name & host:port value helpers.
pub struct GcloudEmulatorEnv {
    pub static fn envVarName(kind: GcloudEmulatorKind): []const u8 {
        return switch (kind) {
            .PubSub => "PUBSUB_EMULATOR_HOST",
            .Datastore => "DATASTORE_EMULATOR_HOST",
            .Firestore => "FIRESTORE_EMULATOR_HOST",
            .Bigtable => "BIGTABLE_EMULATOR_HOST",
            .Spanner => "SPANNER_EMULATOR_HOST",
        };
    }

    pub static fn formatHostPort(alloc: std.mem.Allocator, host: []const u8, port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "{s}:{d}", .{ host, port });
    }
}
