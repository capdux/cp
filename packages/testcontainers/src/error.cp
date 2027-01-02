// Error types and rich diagnostic structures for testcontainers (src/core/error.rs, client.rs, endpoint.rs, compose/error.rs).

const std = @import("std");
import { OwnedBytes } from "cap:col";

fn dupeBytes(alloc: std.mem.Allocator, s: []const u8): ([]u8)! {
    let b = OwnedBytes.fromSlice(alloc, s)?;
    return b.toOwnedSlice();
}

fn freeBytes(alloc: std.mem.Allocator, s: []u8) {
    if (s.len == 0) return;
    let b = OwnedBytes{ alloc: alloc, buf: s, len: s.len, items: s };
    b.deinit();
}

/// Low-level CP error set returned by fallible testcontainers operations.
pub error TcErr {
    ClientError,
    PortNotExposed,
    PortNotMapped,
    WaitTimeout,
    WaitFailed,
    ContainerNotFound,
    ContainerNotRunning,
    ExecFailed,
    InvalidConfig,
    InvalidMount,
    InvalidImageReference,
    InvalidPortSpec,
    CopyFailed,
    NetworkError,
    BuildFailed,
    ComposeFailed,
    HttpWaitFailed,
    UnexpectedEof,
    OutOfMemory,
}

/// Describes missing container metadata when an expected field is absent.
pub struct ContainerMissingInfo {
    container_id: []u8 = [],
    missing_field: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, container_id: []const u8, missing_field: []const u8): ContainerMissingInfo! {
        const cid = dupeBytes(alloc, container_id)?;
        errdefer freeBytes(alloc, cid);
        return ContainerMissingInfo{
            container_id: cid,
            missing_field: dupeBytes(alloc, missing_field)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.container_id.len > 0) { freeBytes(alloc, _.container_id); _.container_id = []; }
        if (_.missing_field.len > 0) { freeBytes(alloc, _.missing_field); _.missing_field = []; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(
            alloc,
            "container '{s}' is missing required info: {s}",
            .{ _.container_id, _.missing_field },
        );
    }
}

/// Specific failure category during Docker client operations (src/core/client.rs).
pub enum ClientErrorKind: u8 {
    Init,
    Configuration,
    InvalidDockerHost,
    PullImage,
    CreateContainer,
    StartContainer,
    StopContainer,
    RemoveContainer,
    InspectContainer,
    ExecContainer,
    LogsFailed,
    NetworkFailed,
    BuildFailed,
    CopyFailed,
    Other,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Init => "client_init",
            .Configuration => "configuration",
            .InvalidDockerHost => "invalid_docker_host",
            .PullImage => "pull_image",
            .CreateContainer => "create_container",
            .StartContainer => "start_container",
            .StopContainer => "stop_container",
            .RemoveContainer => "remove_container",
            .InspectContainer => "inspect_container",
            .ExecContainer => "exec_container",
            .LogsFailed => "logs_failed",
            .NetworkFailed => "network_failed",
            .BuildFailed => "build_failed",
            .CopyFailed => "copy_failed",
            .Other => "other",
        };
    }
}

/// Structured Docker client error with category and message.
pub struct ClientError {
    kind: ClientErrorKind = .Other,
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: ClientErrorKind, msg: []const u8): !ClientError {
        return ClientError{
            kind: kind,
            message: dupeBytes(alloc, msg)?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { freeBytes(alloc, _.message); _.message = []; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "docker client error ({s}): {s}", .{ _.kind.asStr(), _.message });
    }
}

/// Failure category while waiting for a container or command to become ready.
pub enum WaitContainerErrorKind: u8 {
    StartupTimeout,
    EndOfStream,
    UnexpectedExitCode,
    Unhealthy,
    HealthcheckNotConfigured,
    HttpFailure,
    LogMismatch,
    Io,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .StartupTimeout => "startup_timeout",
            .EndOfStream => "end_of_stream",
            .UnexpectedExitCode => "unexpected_exit_code",
            .Unhealthy => "unhealthy",
            .HealthcheckNotConfigured => "healthcheck_not_configured",
            .HttpFailure => "http_failure",
            .LogMismatch => "log_mismatch",
            .Io => "io",
        };
    }
}

/// Structured wait-strategy error.
pub struct WaitContainerError {
    kind: WaitContainerErrorKind = .StartupTimeout,
    expected_code: i64? = null,
    actual_code: i64? = null,
    detail: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: WaitContainerErrorKind, detail: []const u8): !WaitContainerError {
        return WaitContainerError{
            kind: kind,
            detail: dupeBytes(alloc, detail)?,
        };
    }

    pub static fn unexpectedExit(alloc: std.mem.Allocator, expected: i64, actual: i64): !WaitContainerError {
        return WaitContainerError{
            kind: .UnexpectedExitCode,
            expected_code: expected,
            actual_code: actual,
            detail: std.fmt.allocPrint(alloc, "expected exit code {d}, got {d}", .{ expected, actual })?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.detail.len > 0) { freeBytes(alloc, _.detail); _.detail = []; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "wait container error ({s}): {s}", .{ _.kind.asStr(), _.detail });
    }
}

/// Error kind during `docker exec` execution.
pub enum ExecErrorKind: u8 {
    CreateFailed,
    StartFailed,
    InspectFailed,
    WaitFailed,
    NonZeroExit,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .CreateFailed => "exec_create_failed",
            .StartFailed => "exec_start_failed",
            .InspectFailed => "exec_inspect_failed",
            .WaitFailed => "exec_wait_failed",
            .NonZeroExit => "exec_non_zero_exit",
        };
    }
}

pub struct ExecError {
    kind: ExecErrorKind = .CreateFailed,
    exit_code: i64? = null,
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: ExecErrorKind, msg: []const u8): !ExecError {
        return ExecError{ kind: kind, message: dupeBytes(alloc, msg)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { freeBytes(alloc, _.message); _.message = []; }
    }
}

/// Error kind for HTTP wait strategies (src/core/wait/http_strategy.rs).
pub enum HttpWaitErrorKind: u8 {
    InvalidPath,
    PortNotExposed,
    RequestFailed,
    StatusCodeMismatch,
    BodyMismatch,
    HeaderMismatch,
    Timeout,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .InvalidPath => "invalid_path",
            .PortNotExposed => "port_not_exposed",
            .RequestFailed => "request_failed",
            .StatusCodeMismatch => "status_code_mismatch",
            .BodyMismatch => "body_mismatch",
            .HeaderMismatch => "header_mismatch",
            .Timeout => "timeout",
        };
    }
}

pub struct HttpWaitError {
    kind: HttpWaitErrorKind = .RequestFailed,
    status_code: u16? = null,
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: HttpWaitErrorKind, msg: []const u8): !HttpWaitError {
        return HttpWaitError{ kind: kind, message: dupeBytes(alloc, msg)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { freeBytes(alloc, _.message); _.message = []; }
    }
}

/// Error kind for Docker Compose operations (src/compose/error.rs).
pub enum ComposeErrorKind: u8 {
    NoComposeFiles,
    CommandFailed,
    ServiceNotFound,
    InvalidProjectName,
    ContainerisedSetupFailed,
    Timeout,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .NoComposeFiles => "no_compose_files",
            .CommandFailed => "command_failed",
            .ServiceNotFound => "service_not_found",
            .InvalidProjectName => "invalid_project_name",
            .ContainerisedSetupFailed => "containerised_setup_failed",
            .Timeout => "timeout",
        };
    }
}

pub struct ComposeError {
    kind: ComposeErrorKind = .CommandFailed,
    exit_code: i32? = null,
    message: []u8 = [],

    pub static fn init(alloc: std.mem.Allocator, kind: ComposeErrorKind, msg: []const u8): !ComposeError {
        return ComposeError{ kind: kind, message: dupeBytes(alloc, msg)? };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.message.len > 0) { freeBytes(alloc, _.message); _.message = []; }
    }
}

/// Error kind for copying files to/from containers (src/core/copy.rs).
pub enum CopyErrorKind: u8 {
    SourceNotFound,
    ArchiveCorrupt,
    TargetPathInvalid,
    PermissionDenied,
    IoError,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .SourceNotFound => "source_not_found",
            .ArchiveCorrupt => "archive_corrupt",
            .TargetPathInvalid => "target_path_invalid",
            .PermissionDenied => "permission_denied",
            .IoError => "io_error",
        };
    }
}

/// Top-level `TestcontainersError` category (src/core/error.rs).
pub enum TestcontainersErrorKind: u8 {
    Client,
    PortNotExposed,
    PortNotMapped,
    WaitContainer,
    MissingInfo,
    Exec,
    Copy,
    Configuration,
    Build,
    Compose,
    Other,

    pub fn asStr(): []const u8 {
        return switch (_) {
            .Client => "client",
            .PortNotExposed => "port_not_exposed",
            .PortNotMapped => "port_not_mapped",
            .WaitContainer => "wait_container",
            .MissingInfo => "missing_info",
            .Exec => "exec",
            .Copy => "copy",
            .Configuration => "configuration",
            .Build => "build",
            .Compose => "compose",
            .Other => "other",
        };
    }
}

pub struct TestcontainersError {
    kind: TestcontainersErrorKind = .Other,
    container_id: ([]u8)? = null,
    port: u16? = null,
    message: []u8 = [],

    pub static fn other(alloc: std.mem.Allocator, msg: []const u8): !TestcontainersError {
        return TestcontainersError{
            kind: .Other,
            message: dupeBytes(alloc, msg)?,
        };
    }

    pub static fn portNotExposed(alloc: std.mem.Allocator, container_id: []const u8, port: u16): !TestcontainersError {
        const cid = dupeBytes(alloc, container_id)?;
        errdefer freeBytes(alloc, cid);
        return TestcontainersError{
            kind: .PortNotExposed,
            container_id: cid,
            port: port,
            message: std.fmt.allocPrint(alloc, "port {d} is not exposed on container {s}", .{ port, container_id })?,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (cid := _.container_id) { freeBytes(alloc, cid); _.container_id = null; }
        if (_.message.len > 0) { freeBytes(alloc, _.message); _.message = []; }
    }

    pub fn formatDisplay(alloc: std.mem.Allocator): ([]u8)! {
        return std.fmt.allocPrint(alloc, "testcontainers error [{s}]: {s}", .{ _.kind.asStr(), _.message });
    }
}
