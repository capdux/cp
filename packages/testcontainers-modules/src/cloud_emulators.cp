// Cloud & Object Storage emulator modules: LocalStack, LocalStackPro, Azurite, Google Cloud SDK Emulators, MinIO, RustFS.

const std = @import("std");
import { OwnedBytes } from "cap:col";
import {
    ContainerPort, WaitFor, HttpWaitStrategy, ContainerRequest,
} from "../../testcontainers/src/index.cp";

// === LocalStack (src/localstack/mod.rs) ===
pub const LOCALSTACK_IMAGE: []const u8 = "localstack/localstack";
pub const LOCALSTACK_TAG: []const u8 = "4.5";
pub const LOCALSTACK_PORT: u16 = 4566;

pub struct LocalStack {
    tag: []const u8 = LOCALSTACK_TAG,
    services: ([]const u8)? = null,
    default_region: []const u8 = "us-east-1",

    pub static fn init(): LocalStack { return LocalStack{}; }
    pub fn withTag(*_, tag: []const u8): *LocalStack { _.tag = tag; return _; }
    pub fn withServices(*_, services: []const u8): *LocalStack { _.services = services; return _; }
    pub fn withRegion(*_, region: []const u8): *LocalStack { _.default_region = region; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, LOCALSTACK_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(LOCALSTACK_PORT))?;
        req.addEnvVar(alloc, "AWS_DEFAULT_REGION", _.default_region)?;
        if (svcs := _.services) req.addEnvVar(alloc, "SERVICES", svcs)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready.")?)?;
        return req;
    }
}

// === LocalStack Pro (src/localstack/pro.rs) ===
pub const LOCALSTACK_PRO_IMAGE: []const u8 = "localstack/localstack-pro";

pub struct LocalStackPro {
    tag: []const u8 = LOCALSTACK_TAG,
    auth_token: []const u8 = "",
    services: ([]const u8)? = null,

    pub static fn init(auth_token: []const u8): LocalStackPro {
        return LocalStackPro{ auth_token: auth_token };
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, LOCALSTACK_PRO_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(LOCALSTACK_PORT))?;
        req.addEnvVar(alloc, "LOCALSTACK_AUTH_TOKEN", _.auth_token)?;
        if (svcs := _.services) req.addEnvVar(alloc, "SERVICES", svcs)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Ready.")?)?;
        return req;
    }
}

// === Azurite Azure Storage Emulator (src/azurite/mod.rs) ===
pub const AZURITE_IMAGE: []const u8 = "mcr.microsoft.com/azure-storage/azurite";
pub const AZURITE_TAG: []const u8 = "3.34.0";
pub const AZURITE_BLOB_PORT: u16 = 10000;
pub const AZURITE_QUEUE_PORT: u16 = 10001;
pub const AZURITE_TABLE_PORT: u16 = 10002;

pub struct Azurite {
    tag: []const u8 = AZURITE_TAG,
    in_memory: bool = true,
    skip_api_version_check: bool = false,

    pub static fn init(): Azurite { return Azurite{}; }
    pub fn withTag(*_, tag: []const u8): *Azurite { _.tag = tag; return _; }
    pub fn withSkipApiVersionCheck(*_, skip: bool): *Azurite { _.skip_api_version_check = skip; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, AZURITE_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(AZURITE_BLOB_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(AZURITE_QUEUE_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(AZURITE_TABLE_PORT))?;
        req.addCmdArg(alloc, "azurite")?;
        if (_.in_memory) req.addCmdArg(alloc, "--inMemoryPersistence")?;
        if (_.skip_api_version_check) req.addCmdArg(alloc, "--skipApiVersionCheck")?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Azurite Table service is successfully listening")?)?;
        return req;
    }
}

// === Google Cloud SDK Emulators (src/google_cloud_sdk_emulators/mod.rs) ===
pub const GCLOUD_SDK_IMAGE: []const u8 = "google/cloud-sdk";
pub const GCLOUD_SDK_TAG: []const u8 = "362.0.0-emulators";

pub enum GcloudEmulatorKind: u8 {
    PubSub,
    Datastore,
    Firestore,
    Bigtable,
    Spanner,

    pub fn defaultPort(): u16 {
        return switch (_) {
            .PubSub => 8085,
            .Datastore => 8081,
            .Firestore => 8080,
            .Bigtable => 8086,
            .Spanner => 9010,
        };
    }

    pub fn subcommand(): []const u8 {
        return switch (_) {
            .PubSub => "pubsub",
            .Datastore => "datastore",
            .Firestore => "firestore",
            .Bigtable => "bigtable",
            .Spanner => "spanner",
        };
    }
}

pub struct CloudSdk {
    tag: []const u8 = GCLOUD_SDK_TAG,
    emulator: GcloudEmulatorKind = .PubSub,
    project: []const u8 = "test-project",

    pub static fn pubsub(): CloudSdk { return CloudSdk{ emulator: .PubSub }; }
    pub static fn datastore(project: []const u8): CloudSdk { return CloudSdk{ emulator: .Datastore, project: project }; }
    pub static fn firestore(): CloudSdk { return CloudSdk{ emulator: .Firestore }; }
    pub static fn bigtable(): CloudSdk { return CloudSdk{ emulator: .Bigtable }; }
    pub static fn spanner(): CloudSdk { return CloudSdk{ emulator: .Spanner }; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, GCLOUD_SDK_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        const port = _.emulator.defaultPort();
        req.addExposedPort(alloc, ContainerPort.tcp(port))?;
        req.addCmdArg(alloc, "gcloud")?;
        req.addCmdArg(alloc, "beta")?;
        req.addCmdArg(alloc, "emulators")?;
        req.addCmdArg(alloc, _.emulator.subcommand())?;
        req.addCmdArg(alloc, "start")?;
        let hp = OwnedBytes.init(alloc);
        hp.appendFmt("--host-port=0.0.0.0:{d}", .{port})?;
        req.addCmdArg(alloc, hp.asSlice())?;
        req.addWaitFor(alloc, WaitFor.messageOnStderr(alloc, "Server started, listening on")?)?;
        return req;
    }
}

// === MinIO (src/minio/mod.rs) ===
pub const MINIO_IMAGE: []const u8 = "minio/minio";
pub const MINIO_TAG: []const u8 = "RELEASE.2025-02-28T09-55-16Z";
pub const MINIO_API_PORT: u16 = 9000;
pub const MINIO_CONSOLE_PORT: u16 = 9001;

pub struct MinIO {
    tag: []const u8 = MINIO_TAG,
    root_user: []const u8 = "minioadmin",
    root_password: []const u8 = "minioadmin",

    pub static fn init(): MinIO { return MinIO{}; }
    pub fn withTag(*_, tag: []const u8): *MinIO { _.tag = tag; return _; }
    pub fn withCredentials(*_, user: []const u8, pass: []const u8): *MinIO {
        _.root_user = user;
        _.root_password = pass;
        return _;
    }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, MINIO_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(MINIO_API_PORT))?;
        req.addExposedPort(alloc, ContainerPort.tcp(MINIO_CONSOLE_PORT))?;
        req.addEnvVar(alloc, "MINIO_ROOT_USER", _.root_user)?;
        req.addEnvVar(alloc, "MINIO_ROOT_PASSWORD", _.root_password)?;
        req.addCmdArg(alloc, "server")?;
        req.addCmdArg(alloc, "/data")?;
        req.addCmdArg(alloc, "--console-address")?;
        req.addCmdArg(alloc, ":9001")?;
        let hw = HttpWaitStrategy.init(alloc, "/minio/health/live")?;
        * = hw.withPort(ContainerPort.tcp(MINIO_API_PORT)).withExpectedStatusCode(200);
        req.addWaitFor(alloc, WaitFor.httpStrategy(hw))?;
        return req;
    }
}

// === RustFS S3-compatible storage (src/rustfs/mod.rs) ===
pub const RUSTFS_IMAGE: []const u8 = "rustfs/rustfs";
pub const RUSTFS_TAG: []const u8 = "latest";
pub const RUSTFS_PORT: u16 = 9000;

pub struct RustFS {
    tag: []const u8 = RUSTFS_TAG,
    access_key: []const u8 = "rustfsadmin",
    secret_key: []const u8 = "rustfsadmin",

    pub static fn init(): RustFS { return RustFS{}; }
    pub fn withCredentials(*_, ak: []const u8, sk: []const u8): *RustFS { _.access_key = ak; _.secret_key = sk; return _; }

    pub fn toRequest(alloc: std.mem.Allocator): ContainerRequest! {
        let req = ContainerRequest.init(alloc, RUSTFS_IMAGE, _.tag)?;
        errdefer req.deinit(alloc);
        req.addExposedPort(alloc, ContainerPort.tcp(RUSTFS_PORT))?;
        req.addEnvVar(alloc, "RUSTFS_ACCESS_KEY", _.access_key)?;
        req.addEnvVar(alloc, "RUSTFS_SECRET_KEY", _.secret_key)?;
        req.addWaitFor(alloc, WaitFor.messageOnStdout(alloc, "Starting RustFS")?)?;
        return req;
    }
}
