// Cloud emulator helper utilities: LocalStack services, Azurite connection strings, AWS/MinIO endpoint builders.

const std = @import("std");
import { OwnedBytes, ManagedVec } from "cap:col";
import { ContainerPort, WaitFor, ContainerRequest } from "../../testcontainers/src/index.cp";
import { LOCALSTACK_IMAGE, LOCALSTACK_TAG, LOCALSTACK_PORT } from "./cloud_emulators.cp";

pub const AZURITE_ACCOUNT_NAME: []const u8 = "devstoreaccount1";
pub const AZURITE_ACCOUNT_KEY: []const u8 = "Eby8vdM02xNOcqFlqUwJPLlmEtlCDXJ1OUzFT50uSRZ6IFsuFq2UVErCz4I6tq/K1SZFPTOtr/KBHBeksoGMGw==";

/// AWS service identifiers supported by LocalStack (`SERVICES=...`).
pub enum LocalStackService: u8 {
    S3,
    Sqs,
    Sns,
    DynamoDb,
    Lambda,
    Kms,
    SecretsManager,
    Ssm,
    Iam,
    Sts,
    EventBridge,
    Kinesis,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .S3 => "s3",
            .Sqs => "sqs",
            .Sns => "sns",
            .DynamoDb => "dynamodb",
            .Lambda => "lambda",
            .Kms => "kms",
            .SecretsManager => "secretsmanager",
            .Ssm => "ssm",
            .Iam => "iam",
            .Sts => "sts",
            .EventBridge => "events",
            .Kinesis => "kinesis",
        };
    }
}

/// Builder for LocalStack containers with typed service selection and AWS test credentials.
pub struct LocalStackBuilder {
    tag: []const u8 = LOCALSTACK_TAG,
    region: []const u8 = "us-east-1",
    debug: bool = false,
    services: ManagedVec<LocalStackService> = ManagedVec<LocalStackService>.init(std.heap.page_allocator),

    pub static fn init(): LocalStackBuilder { return LocalStackBuilder{}; }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        _.services.deinit();
    }

    pub fn withRegion(*_, region: []const u8): *LocalStackBuilder { _.region = region; return _; }
    pub fn withDebug(*_, enabled: bool): *LocalStackBuilder { _.debug = enabled; return _; }

    pub fn addService(*_, alloc: std.mem.Allocator, svc: LocalStackService): !void {
        for (s of _.services.items) {
            if (s == svc) return;
        }
        if (_.services.buf.len == 0) _.services.alloc = alloc;
        _.services.push(svc)?;
    }

    fn formatServicesCsvBuf(alloc: std.mem.Allocator): OwnedBytes! {
        let buf = OwnedBytes.init(alloc);
        for (i of 0.._.services.items.len) {
            if (i > 0) buf.appendByte(',')?;
            buf.appendSlice(_.services.items[i].asStr())?;
        }
        return buf;
    }

    pub fn formatServicesCsv(alloc: std.mem.Allocator): ([]u8)! {
        let buf = _.formatServicesCsvBuf(alloc)?;
        return buf.toOwnedSlice();
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, LOCALSTACK_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(LOCALSTACK_PORT))?;
        req.addEnvVar(alloc, "AWS_DEFAULT_REGION", _.region)?;
        req.addEnvVar(alloc, "AWS_ACCESS_KEY_ID", "test")?;
        req.addEnvVar(alloc, "AWS_SECRET_ACCESS_KEY", "test")?;
        if (_.debug) req.addEnvVar(alloc, "DEBUG", "1")?;
        if (_.services.items.len > 0) {
            let csv = _.formatServicesCsvBuf(alloc)?;
            req.addEnvVar(alloc, "SERVICES", csv.asSlice())?;
        }
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready.")?)?;
        return req;
    }

    pub static fn endpointUrl(alloc: std.mem.Allocator, host: []const u8, mapped_port: u16): ([]u8)! {
        return std.fmt.allocPrint(alloc, "http://{s}:{d}", .{ host, mapped_port });
    }
}

/// Format an Azure Storage SDK connection string pointing at an Azurite emulator container.
pub fn formatAzuriteConnectionString(alloc: std.mem.Allocator, host: []const u8, blob_port: u16, queue_port: u16, table_port: u16): ([]u8)! {
    return std.fmt.allocPrint(
        alloc,
        "DefaultEndpointsProtocol=http;AccountName={s};AccountKey={s};BlobEndpoint=http://{s}:{d}/{s};QueueEndpoint=http://{s}:{d}/{s};TableEndpoint=http://{s}:{d}/{s};",
        .{
            AZURITE_ACCOUNT_NAME, AZURITE_ACCOUNT_KEY,
            host, blob_port, AZURITE_ACCOUNT_NAME,
            host, queue_port, AZURITE_ACCOUNT_NAME,
            host, table_port, AZURITE_ACCOUNT_NAME,
        },
    );
}
