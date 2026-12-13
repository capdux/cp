// Type definitions for CP

export error TcErr { ClientError, PortNotExposed, PortNotMapped, WaitTimeout, WaitFailed, ContainerNotFound, ContainerNotRunning, ExecFailed, InvalidConfig, InvalidMount, InvalidImageReference, InvalidPortSpec, CopyFailed, NetworkError, BuildFailed, ComposeFailed, HttpWaitFailed, UnexpectedEof, OutOfMemory }

export class ContainerMissingInfo {
    container_id: []u8,
    missing_field: []u8,
    fn init(alloc: std.mem.Allocator, container_id: &[]u8, missing_field: &[]u8): !ContainerMissingInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum ClientErrorKind {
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
    Other
}

export class ClientError {
    kind: ClientErrorKind,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: ClientErrorKind, msg: &[]u8): !ClientError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum WaitContainerErrorKind {
    StartupTimeout,
    EndOfStream,
    UnexpectedExitCode,
    Unhealthy,
    HealthcheckNotConfigured,
    HttpFailure,
    LogMismatch,
    Io
}

export class WaitContainerError {
    kind: WaitContainerErrorKind,
    expected_code: i64?,
    actual_code: i64?,
    detail: []u8,
    fn init(alloc: std.mem.Allocator, kind: WaitContainerErrorKind, detail: &[]u8): !WaitContainerError;
    fn unexpectedExit(alloc: std.mem.Allocator, expected: i64, actual: i64): !WaitContainerError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum ExecErrorKind {
    CreateFailed,
    StartFailed,
    InspectFailed,
    WaitFailed,
    NonZeroExit
}

export class ExecError {
    kind: ExecErrorKind,
    exit_code: i64?,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: ExecErrorKind, msg: &[]u8): !ExecError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum HttpWaitErrorKind {
    InvalidPath,
    PortNotExposed,
    RequestFailed,
    StatusCodeMismatch,
    BodyMismatch,
    HeaderMismatch,
    Timeout
}

export class HttpWaitError {
    kind: HttpWaitErrorKind,
    status_code: u16?,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: HttpWaitErrorKind, msg: &[]u8): !HttpWaitError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ComposeErrorKind {
    NoComposeFiles,
    CommandFailed,
    ServiceNotFound,
    InvalidProjectName,
    ContainerisedSetupFailed,
    Timeout
}

export class ComposeError {
    kind: ComposeErrorKind,
    exit_code: i32?,
    message: []u8,
    fn init(alloc: std.mem.Allocator, kind: ComposeErrorKind, msg: &[]u8): !ComposeError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum CopyErrorKind {
    SourceNotFound,
    ArchiveCorrupt,
    TargetPathInvalid,
    PermissionDenied,
    IoError
}

export enum TestcontainersErrorKind {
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
    Other
}

export class TestcontainersError {
    kind: TestcontainersErrorKind,
    container_id: ([]u8)?,
    port: u16?,
    message: []u8,
    fn other(alloc: std.mem.Allocator, msg: &[]u8): !TestcontainersError;
    fn portNotExposed(alloc: std.mem.Allocator, container_id: &[]u8, port: u16): !TestcontainersError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatDisplay(alloc: std.mem.Allocator): ![]u8;
}

export enum PortProtocol {
    Tcp,
    Udp,
    Sctp
}

export class ContainerPort {
    port: u16,
    protocol: PortProtocol,
    fn tcp(port: u16): ContainerPort;
    fn udp(port: u16): ContainerPort;
    fn sctp(port: u16): ContainerPort;
    fn asU16(): u16;
    fn isTcp(): bool;
    fn isUdp(): bool;
    fn isSctp(): bool;
    fn eql(other: ContainerPort): bool;
    fn formatDockerKey(alloc: std.mem.Allocator): ![]u8;
    fn parse(spec: &[]u8): !ContainerPort;
}

export class PortMapping {
    host_port: u16,
    container_port: ContainerPort,
    host_ip: (&[]u8)?,
    fn init(host_port: u16, container_port: ContainerPort): PortMapping;
    fn withIp(host_ip: &[]u8, host_port: u16, container_port: ContainerPort): PortMapping;
    fn formatCliFlag(alloc: std.mem.Allocator): ![]u8;
}

export enum HostIpFamily {
    Ipv4,
    Ipv6
}

export class HostPortBinding {
    host_ip: []u8,
    host_port: u16,
    family: HostIpFamily,
    fn init(alloc: std.mem.Allocator, host_ip: &[]u8, host_port: u16): !HostPortBinding;
    fn clone(alloc: std.mem.Allocator): !HostPortBinding;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PortBindingEntry {
    container_port: ContainerPort,
    bindings: std.ArrayList(HostPortBinding),
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !PortBindingEntry;
}

export class Ports {
    entries: std.ArrayList(PortBindingEntry),
    fn init(): Ports;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Ports;
    fn len(): usize;
    fn isEmpty(): bool;
    fn addBinding(_: auto, alloc: std.mem.Allocator, container_port: ContainerPort, host_ip: &[]u8, host_port: u16): !void;
    fn mapToHostPortIpv4(container_port: ContainerPort): u16?;
    fn mapToHostPortIpv6(container_port: ContainerPort): u16?;
    fn mapToHostPort(container_port: ContainerPort): u16?;
    fn hasPort(container_port: ContainerPort): bool;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export enum MountType {
    Bind,
    Volume,
    Tmpfs
}

export enum AccessMode {
    ReadOnly,
    ReadWrite
}

export enum BindPropagation {
    Private,
    RPrivate,
    Shared,
    RShared,
    Slave,
    RSlave
}

export class MountTmpfsOptions {
    size_bytes: i64?,
    mode: u32?,
    fn init(): MountTmpfsOptions;
    fn withSizeBytes(_: auto, size_bytes: i64): &mut MountTmpfsOptions;
    fn withMode(_: auto, mode: u32): &mut MountTmpfsOptions;
}

export class Mount {
    mount_type: MountType,
    source: ([]u8)?,
    target: ([]u8)?,
    access_mode: AccessMode,
    propagation: BindPropagation?,
    tmpfs_options: MountTmpfsOptions?,
    consistency: ([]u8)?,
    fn bindMount(alloc: std.mem.Allocator, host_path: &[]u8, container_path: &[]u8): !Mount;
    fn volumeMount(alloc: std.mem.Allocator, volume_name: &[]u8, container_path: &[]u8): !Mount;
    fn tmpfsMount(alloc: std.mem.Allocator, container_path: &[]u8): !Mount;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Mount;
    fn withAccessMode(_: auto, mode: AccessMode): &mut Mount;
    fn withReadOnly(_: auto): &mut Mount;
    fn withPropagation(_: auto, prop: BindPropagation): &mut Mount;
    fn withTmpfsOptions(_: auto, opts: MountTmpfsOptions): &mut Mount;
    fn validate(): !void;
    fn toDockerJson(alloc: std.mem.Allocator): ![]u8;
    fn formatCliMount(alloc: std.mem.Allocator): ![]u8;
}

export class NetworkAttachment {
    name: []u8,
    aliases: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, name: &[]u8): !NetworkAttachment;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !NetworkAttachment;
    fn addAlias(_: auto, alloc: std.mem.Allocator, alias: &[]u8): !void;
    fn networkName(): &[]u8;
    fn aliasCount(): usize;
    fn hasAlias(alias: &[]u8): bool;
    fn toEndpointConfigJson(alloc: std.mem.Allocator): ![]u8;
}

export class NetworkCreateOptions {
    name: []u8,
    driver: []u8,
    internal: bool,
    attachable: bool,
    subnet: ([]u8)?,
    gateway: ([]u8)?,
    fn init(alloc: std.mem.Allocator, name: &[]u8): !NetworkCreateOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setDriver(_: auto, alloc: std.mem.Allocator, driver: &[]u8): !void;
    fn setSubnet(_: auto, alloc: std.mem.Allocator, subnet: &[]u8): !void;
    fn setGateway(_: auto, alloc: std.mem.Allocator, gateway: &[]u8): !void;
}

export class ManagedNetwork {
    id: []u8,
    name: []u8,
    driver: []u8,
    created_by_tc: bool,
    attached_containers: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, id: &[]u8, name: &[]u8, driver: &[]u8, created_by_tc: bool): !ManagedNetwork;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attachContainer(_: auto, alloc: std.mem.Allocator, container_id: &[]u8): !void;
    fn detachContainer(_: auto, alloc: std.mem.Allocator, container_id: &[]u8): bool;
    fn attachedCount(): usize;
    fn shouldAutoRemove(): bool;
}

export enum HealthStatus {
    None,
    Starting,
    Healthy,
    Unhealthy
}

export class Healthcheck {
    test_cmd: std.ArrayList([]u8),
    interval_ns: i64?,
    timeout_ns: i64?,
    retries: i64?,
    start_period_ns: i64?,
    start_interval_ns: i64?,
    fn empty(): Healthcheck;
    fn none(alloc: std.mem.Allocator): !Healthcheck;
    fn cmdShell(alloc: std.mem.Allocator, shell_cmd: &[]u8): !Healthcheck;
    fn cmd(alloc: std.mem.Allocator, args: &[]&[]u8): !Healthcheck;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !Healthcheck;
    fn withIntervalMs(_: auto, ms: u64): &mut Healthcheck;
    fn withTimeoutMs(_: auto, ms: u64): &mut Healthcheck;
    fn withRetries(_: auto, retries: u32): &mut Healthcheck;
    fn withStartPeriodMs(_: auto, ms: u64): &mut Healthcheck;
    fn withStartIntervalMs(_: auto, ms: u64): &mut Healthcheck;
    fn isDisabled(): bool;
    fn toDockerJson(alloc: std.mem.Allocator): ![]u8;
}

export enum LogSource {
    StdOut = 1,
    StdErr = 2,
    BothStd = 3
}

export class LogFrame {
    source: LogSource,
    payload: []u8,
    fn stdout(alloc: std.mem.Allocator, data: &[]u8): !LogFrame;
    fn stderr(alloc: std.mem.Allocator, data: &[]u8): !LogFrame;
    fn clone(alloc: std.mem.Allocator): !LogFrame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn bytes(): &[]u8;
    fn isStdOut(): bool;
    fn isStdErr(): bool;
    fn encodeDockerFrame(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator): !void;
    fn decodeDockerStream(alloc: std.mem.Allocator, raw: &[]u8): !LogStream;
}

export enum ConsumerLogLevel {
    Trace,
    Debug,
    Info,
    Warn,
    Error
}

export class LoggingConsumer {
    stdout_level: ConsumerLogLevel,
    stderr_level: ConsumerLogLevel,
    prefix: ([]u8)?,
    captured: std.ArrayList([]u8),
    fn init(): LoggingConsumer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withStdoutLevel(_: auto, lvl: ConsumerLogLevel): &mut LoggingConsumer;
    fn withStderrLevel(_: auto, lvl: ConsumerLogLevel): &mut LoggingConsumer;
    fn setPrefix(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): !void;
    fn accept(_: auto, alloc: std.mem.Allocator, frame: LogFrame): !void;
    fn capturedCount(): usize;
}

export class LogStream {
    frames: std.ArrayList(LogFrame),
    fn init(): LogStream;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushStdout(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn pushStderr(_: auto, alloc: std.mem.Allocator, msg: &[]u8): !void;
    fn len(): usize;
    fn countMatches(source: LogSource, needle: &[]u8): usize;
    fn collectBytes(alloc: std.mem.Allocator, source: LogSource): ![]u8;
    fn feedConsumer(alloc: std.mem.Allocator, consumer: &mut LoggingConsumer): !void;
}

export class LogWaitStrategy {
    source: LogSource,
    message: []u8,
    times: usize,
    fn stdout(alloc: std.mem.Allocator, msg: &[]u8): !LogWaitStrategy;
    fn stderr(alloc: std.mem.Allocator, msg: &[]u8): !LogWaitStrategy;
    fn stdoutOrStderr(alloc: std.mem.Allocator, msg: &[]u8): !LogWaitStrategy;
    fn clone(alloc: std.mem.Allocator): !LogWaitStrategy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withTimes(_: auto, times: usize): &mut LogWaitStrategy;
    fn isSatisfied(stream: LogStream): bool;
}

export class HealthWaitStrategy {
    poll_interval_ms: u64,
    fn init(): HealthWaitStrategy;
    fn withPollIntervalMs(_: auto, ms: u64): &mut HealthWaitStrategy;
    fn isSatisfied(status: HealthStatus): bool;
}

export class ExitWaitStrategy {
    poll_interval_ms: u64,
    expected_code: i64?,
    fn init(): ExitWaitStrategy;
    fn withPollIntervalMs(_: auto, ms: u64): &mut ExitWaitStrategy;
    fn withExitCode(_: auto, code: i64): &mut ExitWaitStrategy;
    fn isSatisfied(exit_code: i64?): bool;
}

export class HttpHeaderKV {
    name: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !HttpHeaderKV;
    fn clone(alloc: std.mem.Allocator): !HttpHeaderKV;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HttpProbeResponse {
    status_code: u16,
    body: &[]u8,
    headers: &[]HttpHeaderKV,
}

export class HttpWaitStrategy {
    path: []u8,
    port: ContainerPort?,
    method: []u8,
    use_tls: bool,
    allow_insecure: bool,
    expected_status_code: u16?,
    expected_status_min: u16?,
    expected_status_max: u16?,
    expected_body_contains: ([]u8)?,
    request_headers: std.ArrayList(HttpHeaderKV),
    expected_headers: std.ArrayList(HttpHeaderKV),
    poll_interval_ms: u64,
    fn init(alloc: std.mem.Allocator, path: &[]u8): !HttpWaitStrategy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn clone(alloc: std.mem.Allocator): !HttpWaitStrategy;
    fn withPort(_: auto, port: ContainerPort): &mut HttpWaitStrategy;
    fn withTls(_: auto, enabled: bool): &mut HttpWaitStrategy;
    fn withAllowInsecure(_: auto, allow: bool): &mut HttpWaitStrategy;
    fn withExpectedStatusCode(_: auto, code: u16): &mut HttpWaitStrategy;
    fn withExpectedStatusRange(_: auto, min_code: u16, max_code: u16): &mut HttpWaitStrategy;
    fn withPollIntervalMs(_: auto, ms: u64): &mut HttpWaitStrategy;
    fn setMethod(_: auto, alloc: std.mem.Allocator, method: &[]u8): !void;
    fn setExpectedBodyContains(_: auto, alloc: std.mem.Allocator, substr: &[]u8): !void;
    fn addRequestHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn addExpectedHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn matchesResponse(resp: HttpProbeResponse): bool;
    fn buildUrl(alloc: std.mem.Allocator, host: &[]u8, host_port: u16): ![]u8;
}

export enum WaitForKind {
    Nothing,
    Log,
    DurationMs,
    Healthcheck,
    Http,
    Exit
}

export class WaitFor {
    kind: WaitForKind,
    log: LogWaitStrategy,
    duration_ms: u64,
    health: HealthWaitStrategy,
    http: HttpWaitStrategy,
    exit_strat: ExitWaitStrategy,
    fn nothing(): WaitFor;
    fn millis(ms: u64): WaitFor;
    fn seconds(secs: u64): WaitFor;
    fn healthcheck(): WaitFor;
    fn exit(strat: ExitWaitStrategy): WaitFor;
    fn messageOnStdout(alloc: std.mem.Allocator, msg: &[]u8): !WaitFor;
    fn messageOnStderr(alloc: std.mem.Allocator, msg: &[]u8): !WaitFor;
    fn messageOnEitherStd(alloc: std.mem.Allocator, msg: &[]u8): !WaitFor;
    fn httpStrategy(strat: HttpWaitStrategy): WaitFor;
    fn clone(alloc: std.mem.Allocator): !WaitFor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum CmdWaitForKind {
    Nothing,
    StdOutMessage,
    StdErrMessage,
    Exit,
    ExitCode,
    DurationMs
}

export class CmdWaitFor {
    kind: CmdWaitForKind,
    message: []u8,
    exit_code: i64,
    duration_ms: u64,
    fn nothing(): CmdWaitFor;
    fn exit(): CmdWaitFor;
    fn exitCode(code: i64): CmdWaitFor;
    fn durationMs(ms: u64): CmdWaitFor;
    fn messageOnStdout(alloc: std.mem.Allocator, msg: &[]u8): !CmdWaitFor;
    fn messageOnStderr(alloc: std.mem.Allocator, msg: &[]u8): !CmdWaitFor;
    fn clone(alloc: std.mem.Allocator): !CmdWaitFor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ContainerDropCommand {
    Remove,
    Keep
}

export enum DockerEndpointScheme {
    Unix,
    Tcp,
    Http,
    Https,
    NamedPipe
}

export class DockerEndpoint {
    scheme: DockerEndpointScheme,
    host: []u8,
    port: u16,
    path: []u8,
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !DockerEndpoint;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isLocalSocket(): bool;
    fn isTls(): bool;
    fn defaultContainerHost(): &[]u8;
}

export class PropertyEntry {
    key: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TcConfig {
    docker_host: []u8,
    tls_verify: bool,
    cert_path: ([]u8)?,
    command: ContainerDropCommand,
    ryuk_disabled: bool,
    ryuk_privileged: bool,
    hub_image_name_prefix: ([]u8)?,
    host_override: ([]u8)?,
    properties: std.ArrayList(PropertyEntry),
    fn defaultConfig(alloc: std.mem.Allocator): !TcConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn loadPropertiesText(_: auto, alloc: std.mem.Allocator, content: &[]u8): !void;
    fn applyKeyValue(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn getProperty(key: &[]u8): (&[]u8)?;
    fn resolveEndpoint(alloc: std.mem.Allocator): !DockerEndpoint;
    fn applyImagePrefix(alloc: std.mem.Allocator, image_name: &[]u8): ![]u8;
}

export enum CopyDataSourceKind {
    File,
    Data
}

export class CopyDataSource {
    kind: CopyDataSourceKind,
    file_path: []u8,
    bytes: []u8,
    fn fromFile(alloc: std.mem.Allocator, path: &[]u8): !CopyDataSource;
    fn fromData(alloc: std.mem.Allocator, data: &[]u8): !CopyDataSource;
    fn clone(alloc: std.mem.Allocator): !CopyDataSource;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CopyTargetOptions {
    target_path: []u8,
    mode: u32,
    fn init(alloc: std.mem.Allocator, target_path: &[]u8): !CopyTargetOptions;
    fn withMode(_: auto, mode: u32): &mut CopyTargetOptions;
    fn clone(alloc: std.mem.Allocator): !CopyTargetOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CopyToContainer {
    source: CopyDataSource,
    target: CopyTargetOptions,
    fn fromData(alloc: std.mem.Allocator, data: &[]u8, target_path: &[]u8): !CopyToContainer;
    fn fromFile(alloc: std.mem.Allocator, file_path: &[]u8, target_path: &[]u8): !CopyToContainer;
    fn withMode(_: auto, mode: u32): &mut CopyToContainer;
    fn clone(alloc: std.mem.Allocator): !CopyToContainer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CopyToContainerCollection {
    items_list: std.ArrayList(CopyToContainer),
    fn init(): CopyToContainerCollection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, item: CopyToContainer): !void;
    fn len(): usize;
    fn buildTar(alloc: std.mem.Allocator): ![]u8;
}

export class TarEntry {
    path: []u8,
    mode: u32,
    content: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TarArchiveBuilder {
    buf: std.ArrayList(u8),
    file_count: usize,
    fn init(): TarArchiveBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fileCount(): usize;
    fn addFile(_: auto, alloc: std.mem.Allocator, raw_path: &[]u8, content: &[]u8, mode: u32): !void;
    fn finish(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn extractAll(alloc: std.mem.Allocator, tar_bytes: &[]u8): !std.ArrayList(TarEntry);
}

export enum ImageSelectionKind {
    Tag,
    Digest
}

export class ImageSelection {
    kind: ImageSelectionKind,
    value: []u8,
    fn fromTag(alloc: std.mem.Allocator, tag: &[]u8): !ImageSelection;
    fn fromDigest(alloc: std.mem.Allocator, digest: &[]u8): !ImageSelection;
    fn clone(alloc: std.mem.Allocator): !ImageSelection;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImageReference {
    name: []u8,
    selection: ImageSelection,
    fn fromNameAndTag(alloc: std.mem.Allocator, name: &[]u8, tag: &[]u8): !ImageReference;
    fn fromNameAndDigest(alloc: std.mem.Allocator, name: &[]u8, digest: &[]u8): !ImageReference;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !ImageReference;
    fn clone(alloc: std.mem.Allocator): !ImageReference;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatFull(alloc: std.mem.Allocator): ![]u8;
}

export class StringKV {
    key: []u8,
    value: []u8,
    fn init(alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !StringKV;
    fn clone(alloc: std.mem.Allocator): !StringKV;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExecCommand {
    cmd: std.ArrayList([]u8),
    env_vars: std.ArrayList(StringKV),
    cmd_ready_condition: CmdWaitFor,
    container_ready_conditions: std.ArrayList(WaitFor),
    fn init(alloc: std.mem.Allocator, args: &[]&[]u8): !ExecCommand;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addEnvVar(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn withCmdReadyCondition(_: auto, cond: CmdWaitFor): &mut ExecCommand;
    fn addContainerReadyCondition(_: auto, alloc: std.mem.Allocator, cond: WaitFor): !void;
}

export enum ReuseDirective {
    Never,
    CurrentSession,
    Always
}

export enum CgroupnsMode {
    Private,
    Host
}

export enum HostTargetKind {
    IpAddress,
    HostGateway
}

export class ExtraHost {
    hostname: []u8,
    kind: HostTargetKind,
    ip: []u8,
    fn hostGateway(alloc: std.mem.Allocator, hostname: &[]u8): !ExtraHost;
    fn ipAddr(alloc: std.mem.Allocator, hostname: &[]u8, ip: &[]u8): !ExtraHost;
    fn clone(alloc: std.mem.Allocator): !ExtraHost;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatSpec(alloc: std.mem.Allocator): ![]u8;
}

export class Ulimit {
    name: []u8,
    soft: i64,
    hard: i64,
    fn init(alloc: std.mem.Allocator, name: &[]u8, soft: i64, hard: i64): !Ulimit;
    fn clone(alloc: std.mem.Allocator): !Ulimit;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerState {
    host: []u8,
    ports: Ports,
    fn init(alloc: std.mem.Allocator, host: &[]u8, ports: Ports): !ContainerState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hostPortIpv4(port: ContainerPort): !u16;
    fn hostPortIpv6(port: ContainerPort): !u16;
}

export class ContainerRequest {
    image: ImageReference,
    container_name: ([]u8)?,
    hostname: ([]u8)?,
    entrypoint: ([]u8)?,
    user: ([]u8)?,
    working_dir: ([]u8)?,
    platform: ([]u8)?,
    network: ([]u8)?,
    network_mode: ([]u8)?,
    cmd: std.ArrayList([]u8),
    env_vars: std.ArrayList(StringKV),
    labels: std.ArrayList(StringKV),
    exposed_ports: std.ArrayList(ContainerPort),
    mapped_ports: std.ArrayList(PortMapping),
    mounts: std.ArrayList(Mount),
    networks: std.ArrayList(NetworkAttachment),
    extra_hosts: std.ArrayList(ExtraHost),
    copy_to_sources: std.ArrayList(CopyToContainer),
    wait_for: std.ArrayList(WaitFor),
    cap_add: std.ArrayList([]u8),
    cap_drop: std.ArrayList([]u8),
    ulimits: std.ArrayList(Ulimit),
    healthcheck: Healthcheck?,
    cgroupns_mode: CgroupnsMode?,
    reuse: ReuseDirective,
    privileged: bool,
    readonly_rootfs: bool,
    shm_size: u64?,
    startup_timeout_ms: u64,
    fn init(alloc: std.mem.Allocator, name: &[]u8, tag: &[]u8): !ContainerRequest;
    fn fromImageRef(alloc: std.mem.Allocator, full_ref: &[]u8): !ContainerRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setTag(_: auto, alloc: std.mem.Allocator, tag: &[]u8): !void;
    fn setContainerName(_: auto, alloc: std.mem.Allocator, name: &[]u8): !void;
    fn setHostname(_: auto, alloc: std.mem.Allocator, hostname: &[]u8): !void;
    fn setEntrypoint(_: auto, alloc: std.mem.Allocator, ep: &[]u8): !void;
    fn setUser(_: auto, alloc: std.mem.Allocator, user: &[]u8): !void;
    fn setWorkingDir(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn setPlatform(_: auto, alloc: std.mem.Allocator, plat: &[]u8): !void;
    fn setNetwork(_: auto, alloc: std.mem.Allocator, net: &[]u8): !void;
    fn addCmdArg(_: auto, alloc: std.mem.Allocator, arg: &[]u8): !void;
    fn setCmd(_: auto, alloc: std.mem.Allocator, args: &[]&[]u8): !void;
    fn addEnvVar(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn getEnvVar(key: &[]u8): (&[]u8)?;
    fn addLabel(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn addExposedPort(_: auto, alloc: std.mem.Allocator, port: ContainerPort): !void;
    fn addMappedPort(_: auto, alloc: std.mem.Allocator, mapping: PortMapping): !void;
    fn addMount(_: auto, alloc: std.mem.Allocator, mount: Mount): !void;
    fn addWaitFor(_: auto, alloc: std.mem.Allocator, cond: WaitFor): !void;
    fn addCopyTo(_: auto, alloc: std.mem.Allocator, copy_item: CopyToContainer): !void;
    fn addCapAdd(_: auto, alloc: std.mem.Allocator, cap: &[]u8): !void;
    fn withPrivileged(_: auto, is_priv: bool): &mut ContainerRequest;
    fn withShmSize(_: auto, bytes: u64): &mut ContainerRequest;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ContainerRequest;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ContainerRequest;
    fn withCgroupnsMode(_: auto, mode: CgroupnsMode): &mut ContainerRequest;
    fn withHealthcheck(_: auto, hc: Healthcheck): &mut ContainerRequest;
}

export class BuildImageOptions {
    skip_if_exists: bool,
    no_cache: bool,
    pull: bool,
    rm_intermediate: bool,
    target_stage: ([]u8)?,
    platform: ([]u8)?,
    build_args: std.ArrayList(StringKV),
    labels: std.ArrayList(StringKV),
    fn init(): BuildImageOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withSkipIfExists(_: auto, skip: bool): &mut BuildImageOptions;
    fn withNoCache(_: auto, no_cache: bool): &mut BuildImageOptions;
    fn withPull(_: auto, pull: bool): &mut BuildImageOptions;
    fn addBuildArg(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn addLabel(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn setTargetStage(_: auto, alloc: std.mem.Allocator, stage: &[]u8): !void;
    fn setPlatform(_: auto, alloc: std.mem.Allocator, plat: &[]u8): !void;
}

export class BuildContextFile {
    target_path: []u8,
    content: []u8,
    mode: u32,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildContextBuilder {
    files: std.ArrayList(BuildContextFile),
    fn init(): BuildContextBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withDockerfileString(_: auto, alloc: std.mem.Allocator, dockerfile: &[]u8): !void;
    fn withData(_: auto, alloc: std.mem.Allocator, target_path: &[]u8, data: &[]u8): !void;
    fn fileCount(): usize;
    fn hasDockerfile(): bool;
    fn collectTar(alloc: std.mem.Allocator): ![]u8;
}

export class GenericBuildableImage {
    descriptor: ImageReference,
    context: BuildContextBuilder,
    options: BuildImageOptions,
    fn init(alloc: std.mem.Allocator, name: &[]u8, tag: &[]u8): !GenericBuildableImage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withDockerfileString(_: auto, alloc: std.mem.Allocator, content: &[]u8): !void;
    fn withData(_: auto, alloc: std.mem.Allocator, target_path: &[]u8, data: &[]u8): !void;
    fn intoContainerRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export fn buildSocatRequest(alloc: std.mem.Allocator, listen_port: u16, target_host: &[]u8, target_port: u16): !ContainerRequest;
export fn buildDockerCliRequest(alloc: std.mem.Allocator, tag: &[]u8): !ContainerRequest;
export enum ContainerStatus {
    Created,
    Running,
    Paused,
    Exited,
    Removed
}

export class ExecResult {
    exit_code: i64,
    stdout_bytes: []u8,
    stderr_bytes: []u8,
    fn init(alloc: std.mem.Allocator, exit_code: i64, stdout_b: &[]u8, stderr_b: &[]u8): !ExecResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn exitCode(): i64;
    fn stdout(): &[]u8;
    fn stderr(): &[]u8;
    fn isSuccess(): bool;
}

export class ContainerRecord {
    id: []u8,
    name: []u8,
    image_ref: []u8,
    status: ContainerStatus,
    health: HealthStatus,
    exit_code: i64?,
    ports: Ports,
    logs: LogStream,
    env_vars: std.ArrayList(StringKV),
    labels: std.ArrayList(StringKV),
    bridge_ip: []u8,
    created_at_ms: i64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getLabel(key: &[]u8): (&[]u8)?;
}

export class DockerClient {
    config: TcConfig,
    session_id: []u8,
    containers: std.ArrayList(ContainerRecord),
    networks: std.ArrayList(ManagedNetwork),
    pulled_images: std.ArrayList([]u8),
    next_container_seq: u64,
    next_ephemeral_port: u16,
    next_network_seq: u64,
    fn init(alloc: std.mem.Allocator, config: TcConfig, session_id: &[]u8): !DockerClient;
    fn defaultClient(alloc: std.mem.Allocator): !DockerClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn dockerHost(): &[]u8;
    fn resolveHost(alloc: std.mem.Allocator): ![]u8;
    fn pullImage(_: auto, alloc: std.mem.Allocator, image_ref: &[]u8): !void;
    fn hasImage(image_ref: &[]u8): bool;
    fn buildImage(_: auto, alloc: std.mem.Allocator, buildable: &mut GenericBuildableImage): ![]u8;
    fn createContainer(_: auto, alloc: std.mem.Allocator, req: &mut ContainerRequest): ![]u8;
    fn findContainer(_: auto, id: &[]u8): (&mut ContainerRecord)?;
    fn startContainer(_: auto, id: &[]u8): !void;
    fn stopContainer(_: auto, id: &[]u8): !void;
    fn pauseContainer(_: auto, id: &[]u8): !void;
    fn unpauseContainer(_: auto, id: &[]u8): !void;
    fn removeContainer(_: auto, alloc: std.mem.Allocator, id: &[]u8): !void;
    fn appendContainerStdout(_: auto, alloc: std.mem.Allocator, id: &[]u8, line: &[]u8): !void;
    fn appendContainerStderr(_: auto, alloc: std.mem.Allocator, id: &[]u8, line: &[]u8): !void;
    fn getPorts(_: auto, alloc: std.mem.Allocator, id: &[]u8): !Ports;
    fn isRunning(_: auto, id: &[]u8): !bool;
    fn exitCode(_: auto, id: &[]u8): !i64?;
    fn checkWaitCondition(_: auto, id: &[]u8, cond: WaitFor, http_probe: HttpProbeResponse?): !bool;
    fn execCommand(_: auto, alloc: std.mem.Allocator, id: &[]u8, cmd: &mut ExecCommand): !ExecResult;
    fn ensureNetwork(_: auto, alloc: std.mem.Allocator, name: &[]u8): !&[]u8;
    fn attachToNetwork(_: auto, alloc: std.mem.Allocator, net_name: &[]u8, container_id: &[]u8): !void;
    fn containerCount(): usize;
    fn networkCount(): usize;
    fn buildCreatePayloadJson(alloc: std.mem.Allocator, req: &mut ContainerRequest): ![]u8;
}

export class RawContainer {
    id: []u8,
    image_ref: []u8,
    client: &mut DockerClient,
    dropped: bool,
    keep_on_drop: bool,
    fn init(alloc: std.mem.Allocator, id: &[]u8, image_ref: &[]u8, client: &mut DockerClient, keep: bool): !RawContainer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn containerId(): &[]u8;
    fn imageName(): &[]u8;
    fn ports(alloc: std.mem.Allocator): !Ports;
    fn getHostPortIpv4(alloc: std.mem.Allocator, internal_port: ContainerPort): !u16;
    fn getHostPortIpv6(alloc: std.mem.Allocator, internal_port: ContainerPort): !u16;
    fn getHost(alloc: std.mem.Allocator): ![]u8;
    fn getBridgeIpAddress(alloc: std.mem.Allocator): ![]u8;
    fn isRunning(): !bool;
    fn exitCode(): !i64?;
    fn start(): !void;
    fn stop(): !void;
    fn pause(): !void;
    fn unpause(): !void;
    fn rm(_: auto, alloc: std.mem.Allocator): !void;
    fn stdoutToVec(alloc: std.mem.Allocator): ![]u8;
    fn stderrToVec(alloc: std.mem.Allocator): ![]u8;
    fn exec(alloc: std.mem.Allocator, cmd: &mut ExecCommand): !ExecResult;
}

export class Container {
    raw: RawContainer,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn id(): &[]u8;
    fn imageRef(): &[]u8;
    fn getHost(alloc: std.mem.Allocator): ![]u8;
    fn getHostPortIpv4(alloc: std.mem.Allocator, port: ContainerPort): !u16;
    fn getHostPortIpv6(alloc: std.mem.Allocator, port: ContainerPort): !u16;
    fn getBridgeIpAddress(alloc: std.mem.Allocator): ![]u8;
    fn isRunning(): !bool;
    fn exitCode(): !i64?;
    fn start(): !void;
    fn stop(): !void;
    fn pause(): !void;
    fn unpause(): !void;
    fn rm(_: auto, alloc: std.mem.Allocator): !void;
    fn stdoutToVec(alloc: std.mem.Allocator): ![]u8;
    fn stderrToVec(alloc: std.mem.Allocator): ![]u8;
    fn exec(alloc: std.mem.Allocator, cmd: &mut ExecCommand): !ExecResult;
    fn getEndpoint(alloc: std.mem.Allocator, port: ContainerPort): ![]u8;
}

export class ContainerAsync {
    raw: RawContainer,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn id(): &[]u8;
    fn imageRef(): &[]u8;
    fn getHost(alloc: std.mem.Allocator): ![]u8;
    fn getHostPortIpv4(alloc: std.mem.Allocator, port: ContainerPort): !u16;
    fn getBridgeIpAddress(alloc: std.mem.Allocator): ![]u8;
    fn isRunning(): !bool;
    fn start(): !void;
    fn stop(): !void;
    fn rm(_: auto, alloc: std.mem.Allocator): !void;
    fn exec(alloc: std.mem.Allocator, cmd: &mut ExecCommand): !ExecResult;
}

export class ContainerRunner {
    client: &mut DockerClient,
    watchdog: &mut Watchdog,
    fn init(client: &mut DockerClient, watchdog: &mut Watchdog): ContainerRunner;
    fn startSync(_: auto, alloc: std.mem.Allocator, req: &mut ContainerRequest): !Container;
    fn startAsync(_: auto, alloc: std.mem.Allocator, req: &mut ContainerRequest): !ContainerAsync;
}

export class Watchdog {
    tracked_ids: std.ArrayList([]u8),
    cleaned_count: u64,
    fn init(): Watchdog;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn register(_: auto, alloc: std.mem.Allocator, container_id: &[]u8): !void;
    fn unregister(_: auto, alloc: std.mem.Allocator, container_id: &[]u8): bool;
    fn trackedCount(): usize;
    fn cleanupAll(_: auto, alloc: std.mem.Allocator, client: &mut DockerClient): usize;
    fn cleanupBySession(_: auto, alloc: std.mem.Allocator, client: &mut DockerClient, session_id: &[]u8): !usize;
}

export enum ComposeMode {
    Local,
    Containerised,
    Auto
}

export class LocalComposeOptions {
    compose_files: std.ArrayList([]u8),
    project_name: ([]u8)?,
    env_vars: std.ArrayList(StringKV),
    profiles: std.ArrayList([]u8),
    build: bool,
    pull: bool,
    remove_volumes: bool,
    wait_timeout_secs: u64,
    fn init(): LocalComposeOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFile(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn setProjectName(_: auto, alloc: std.mem.Allocator, name: &[]u8): !void;
    fn addEnvVar(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn addProfile(_: auto, alloc: std.mem.Allocator, profile: &[]u8): !void;
    fn withBuild(_: auto, enabled: bool): &mut LocalComposeOptions;
    fn withPull(_: auto, enabled: bool): &mut LocalComposeOptions;
    fn withRemoveVolumes(_: auto, enabled: bool): &mut LocalComposeOptions;
    fn withWaitTimeoutSecs(_: auto, secs: u64): &mut LocalComposeOptions;
    fn buildUpArgs(alloc: std.mem.Allocator): !std.ArrayList([]u8);
    fn buildDownArgs(alloc: std.mem.Allocator): !std.ArrayList([]u8);
}

export class ComposeServiceEntry {
    service_name: []u8,
    container_id: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ComposeStack {
    project_name: []u8,
    mode: ComposeMode,
    services: std.ArrayList(ComposeServiceEntry),
    client: &mut DockerClient,
    is_down: bool,
    fn init(alloc: std.mem.Allocator, project_name: &[]u8, mode: ComposeMode, client: &mut DockerClient): !ComposeStack;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn startService(_: auto, alloc: std.mem.Allocator, service_name: &[]u8, req: &mut ContainerRequest): !&[]u8;
    fn serviceContainerId(service_name: &[]u8): (&[]u8)?;
    fn serviceHostPort(alloc: std.mem.Allocator, service_name: &[]u8, port: ContainerPort): !u16;
    fn serviceCount(): usize;
    fn down(_: auto, alloc: std.mem.Allocator);
}

export enum RestartPolicyName {
    Empty,
    No,
    Always,
    UnlessStopped,
    OnFailure
}

export class RestartPolicy {
    name: RestartPolicyName,
    maximum_retry_count: i64,
    fn no(): RestartPolicy;
    fn always(): RestartPolicy;
    fn unlessStopped(): RestartPolicy;
    fn onFailure(max_retries: i64): RestartPolicy;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DeviceMapping {
    path_on_host: []u8,
    path_in_container: []u8,
    cgroup_permissions: []u8,
    fn init(alloc: std.mem.Allocator, host_path: &[]u8, container_path: &[]u8, perms: &[]u8): !DeviceMapping;
    fn clone(alloc: std.mem.Allocator): !DeviceMapping;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DockerLogConfig {
    driver_type: []u8,
    options: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, driver: &[]u8): !DockerLogConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addOption(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ResourceLimits {
    memory_bytes: i64?,
    memory_swap_bytes: i64?,
    memory_reservation_bytes: i64?,
    nano_cpus: i64?,
    cpu_shares: i64?,
    cpu_period: i64?,
    cpu_quota: i64?,
    pids_limit: i64?,
    oom_kill_disable: bool,
    fn init(): ResourceLimits;
    fn withMemoryMb(_: auto, mb: i64): &mut ResourceLimits;
    fn withCpus(_: auto, cpus: f64): &mut ResourceLimits;
    fn withPidsLimit(_: auto, limit: i64): &mut ResourceLimits;
    fn hasAnyLimit(): bool;
}

export class DockerHostConfig {
    binds: std.ArrayList([]u8),
    mounts: std.ArrayList(Mount),
    extra_hosts: std.ArrayList(ExtraHost),
    cap_add: std.ArrayList([]u8),
    cap_drop: std.ArrayList([]u8),
    security_opt: std.ArrayList([]u8),
    sysctls: std.ArrayList(StringKV),
    devices: std.ArrayList(DeviceMapping),
    ulimits: std.ArrayList(Ulimit),
    network_mode: ([]u8)?,
    pid_mode: ([]u8)?,
    ipc_mode: ([]u8)?,
    uts_mode: ([]u8)?,
    userns_mode: ([]u8)?,
    cgroupns_mode: CgroupnsMode?,
    restart_policy: RestartPolicy,
    log_config: DockerLogConfig?,
    limits: ResourceLimits,
    privileged: bool,
    publish_all_ports: bool,
    readonly_rootfs: bool,
    auto_remove: bool,
    shm_size: u64?,
    fn init(): DockerHostConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn fromRequest(alloc: std.mem.Allocator, req: &mut ContainerRequest): !DockerHostConfig;
    fn addSecurityOpt(_: auto, alloc: std.mem.Allocator, opt: &[]u8): !void;
    fn addSysctl(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn addDevice(_: auto, alloc: std.mem.Allocator, dev: DeviceMapping): !void;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ExecCreateConfig {
    attach_stdin: bool,
    attach_stdout: bool,
    attach_stderr: bool,
    tty: bool,
    privileged: bool,
    user: ([]u8)?,
    working_dir: ([]u8)?,
    cmd: std.ArrayList([]u8),
    env: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, args: &[]&[]u8): !ExecCreateConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class DockerApiPaths {
    api_version: &[]u8,
    fn init(): DockerApiPaths;
    fn ping(alloc: std.mem.Allocator): ![]u8;
    fn version(alloc: std.mem.Allocator): ![]u8;
    fn createContainer(alloc: std.mem.Allocator, name: (&[]u8)?): ![]u8;
    fn startContainer(alloc: std.mem.Allocator, id: &[]u8): ![]u8;
    fn stopContainer(alloc: std.mem.Allocator, id: &[]u8, timeout_secs: u32?): ![]u8;
    fn removeContainer(alloc: std.mem.Allocator, id: &[]u8, force: bool, volumes: bool): ![]u8;
    fn inspectContainer(alloc: std.mem.Allocator, id: &[]u8): ![]u8;
    fn containerLogs(alloc: std.mem.Allocator, id: &[]u8, stdout_flag: bool, stderr_flag: bool, follow: bool): ![]u8;
    fn containerArchive(alloc: std.mem.Allocator, id: &[]u8, path: &[]u8): ![]u8;
    fn createExec(alloc: std.mem.Allocator, id: &[]u8): ![]u8;
    fn startExec(alloc: std.mem.Allocator, exec_id: &[]u8): ![]u8;
    fn inspectExec(alloc: std.mem.Allocator, exec_id: &[]u8): ![]u8;
    fn pullImage(alloc: std.mem.Allocator, from_image: &[]u8, tag: &[]u8): ![]u8;
    fn buildImage(alloc: std.mem.Allocator, tag: &[]u8, nocache: bool): ![]u8;
    fn createNetwork(alloc: std.mem.Allocator): ![]u8;
    fn removeNetwork(alloc: std.mem.Allocator, id: &[]u8): ![]u8;
}

export enum ResolvedHostKind {
    Domain,
    Ipv4,
    Ipv6
}

export class ResolvedHost {
    kind: ResolvedHostKind,
    value: []u8,
    fn localhost(alloc: std.mem.Allocator): !ResolvedHost;
    fn ipv4(alloc: std.mem.Allocator, addr: &[]u8): !ResolvedHost;
    fn ipv6(alloc: std.mem.Allocator, addr: &[]u8): !ResolvedHost;
    fn domain(alloc: std.mem.Allocator, name: &[]u8): !ResolvedHost;
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !ResolvedHost;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): &[]u8;
    fn formatAuthority(alloc: std.mem.Allocator, port: u16): ![]u8;
}

export enum ContainerRuntimeKind {
    DockerEngine,
    DockerDesktop,
    Podman,
    Colima,
    OrbStack,
    RancherDesktop,
    Lima,
    Unknown
}

export class SocketCandidate {
    runtime: ContainerRuntimeKind,
    endpoint_uri: []u8,
    priority: u8,
    fn init(alloc: std.mem.Allocator, rt: ContainerRuntimeKind, uri: &[]u8, prio: u8): !SocketCandidate;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HostResolver {
    inside_container: bool,
    default_gateway_ip: ([]u8)?,
    host_override: ([]u8)?,
    fn init(): HostResolver;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setInsideContainer(_: auto, inside: bool): &mut HostResolver;
    fn setDefaultGateway(_: auto, alloc: std.mem.Allocator, ip: &[]u8): !void;
    fn setHostOverride(_: auto, alloc: std.mem.Allocator, host: &[]u8): !void;
    fn resolve(alloc: std.mem.Allocator, endpoint: DockerEndpoint): !ResolvedHost;
    fn parseProcNetRouteGateway(alloc: std.mem.Allocator, route_text: &[]u8): !([]u8)?;
    fn defaultSocketCandidates(alloc: std.mem.Allocator, home_dir: &[]u8, xdg_runtime: &[]u8): !std.ArrayList(SocketCandidate);
}

export class ReuseFingerprint {
    hash_lo: u64,
    hash_hi: u64,
    hex: [32]u8,
    fn compute(req: &mut ContainerRequest): ReuseFingerprint;
    fn asHex(_: auto): &[]u8;
    fn eql(other: ReuseFingerprint): bool;
}

export class ReuseLookupResult {
    found: bool,
    container_id: ([]u8)?,
    fingerprint_hex: [32]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ReuseEvaluator {
    hits: u64,
    misses: u64,
    fn init(): ReuseEvaluator;
    fn findReusable(_: auto, alloc: std.mem.Allocator, client: &mut DockerClient, req: &mut ContainerRequest): !ReuseLookupResult;
    fn stampReuseLabel(alloc: std.mem.Allocator, req: &mut ContainerRequest): !ReuseFingerprint;
    fn hitCount(): u64;
    fn missCount(): u64;
}

export class RyukFilter {
    key: []u8,
    value: []u8,
    fn label(alloc: std.mem.Allocator, label_key: &[]u8, label_val: &[]u8): !RyukFilter;
    fn containerId(alloc: std.mem.Allocator, cid: &[]u8): !RyukFilter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn formatEncoded(alloc: std.mem.Allocator): ![]u8;
}

export class RyukProtocolCodec {
    fn encodeFilters(alloc: std.mem.Allocator, filters: &[]RyukFilter): ![]u8;
    fn isAckResponse(line: &[]u8): bool;
    fn buildRyukContainerRequest(alloc: std.mem.Allocator, privileged: bool): !ContainerRequest;
}

export class CleanupReport {
    containers_stopped: usize,
    containers_removed: usize,
    networks_removed: usize,
    filters_acknowledged: usize,
}

export class RyukSession {
    session_id: []u8,
    filters: std.ArrayList(RyukFilter),
    acked_count: usize,
    active: bool,
    fn init(alloc: std.mem.Allocator, session_id: &[]u8): !RyukSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFilter(_: auto, alloc: std.mem.Allocator, filter: RyukFilter): !void;
    fn encodeRegistrationLine(alloc: std.mem.Allocator): ![]u8;
    fn recordAck(_: auto, response_line: &[]u8): bool;
    fn reapLocal(_: auto, alloc: std.mem.Allocator, client: &mut DockerClient): !CleanupReport;
}

export class ParsedHttpResponse {
    status_code: u16,
    reason: []u8,
    headers: std.ArrayList(HttpHeaderKV),
    body: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn asProbeResponse(): HttpProbeResponse;
}

export class HttpProbeCodec {
    fn encodeRequest(alloc: std.mem.Allocator, strat: &mut HttpWaitStrategy, host: &[]u8, port: u16): ![]u8;
    fn encodeBasicAuth(alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8): ![]u8;
    fn decodeResponse(alloc: std.mem.Allocator, raw: &[]u8): !ParsedHttpResponse;
}

export class WaitBudget {
    timeout_ms: u64,
    initial_interval_ms: u64,
    max_interval_ms: u64,
    elapsed_ms: u64,
    attempts: u32,
    fn init(timeout_ms: u64): WaitBudget;
    fn isExpired(): bool;
    fn remainingMs(): u64;
    fn nextStepMs(_: auto): u64?;
}

export enum TarEntryKind {
    RegularFile = 48,
    Symlink = 50,
    Directory = 53
}

export class ExtendedTarMember {
    path: []u8,
    kind: TarEntryKind,
    mode: u32,
    link_target: []u8,
    content: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn sanitizeContainerPath(alloc: std.mem.Allocator, raw_path: &[]u8): ![]u8;
export fn verifyTarHeaderChecksum(hdr: &[]u8): bool;
export class ExtendedTarArchive {
    buf: std.ArrayList(u8),
    member_count: usize,
    fn init(): ExtendedTarArchive;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addDirectory(_: auto, alloc: std.mem.Allocator, raw_path: &[]u8, mode: u32): !void;
    fn addSymlink(_: auto, alloc: std.mem.Allocator, raw_path: &[]u8, target: &[]u8): !void;
    fn addRegularFile(_: auto, alloc: std.mem.Allocator, raw_path: &[]u8, content: &[]u8, mode: u32): !void;
    fn writeHeader(_: auto, alloc: std.mem.Allocator, path: &[]u8, kind: TarEntryKind, mode: u32, size: usize, link_target: &[]u8): !void;
    fn finish(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class ContainerisedComposeOptions {
    docker_cli_tag: []u8,
    project_directory: ([]u8)?,
    docker_socket_path: []u8,
    compose_files: std.ArrayList([]u8),
    env_vars: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator): !ContainerisedComposeOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setProjectDirectory(_: auto, alloc: std.mem.Allocator, dir: &[]u8): !void;
    fn addFile(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
}

export class AutoComposeOptions {
    prefer_local: bool,
    local_cli_available: bool,
    project_name: ([]u8)?,
    fn init(): AutoComposeOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn resolveMode(): ComposeMode;
}

export class ComposeServiceSpec {
    name: []u8,
    image: []u8,
    ports: std.ArrayList([]u8),
    environment: std.ArrayList(StringKV),
    depends_on: std.ArrayList([]u8),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ComposeFileModel {
    services: std.ArrayList(ComposeServiceSpec),
    fn init(): ComposeFileModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parseYaml(alloc: std.mem.Allocator, yaml: &[]u8): !ComposeFileModel;
    fn serviceCount(): usize;
    fn startupOrder(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
    fn indexOfService(name: &[]u8): usize?;
}

export enum PullPolicy {
    Always,
    IfMissing,
    Never
}

export enum PipelinePhase {
    PullImage,
    ReuseLookup,
    CreateNetwork,
    CreateContainer,
    CopyToContainer,
    StartContainer,
    WaitForReady,
    CleanupOnFailure
}

export class PipelineTrace {
    phases: std.ArrayList(PipelinePhase),
    reused_existing: bool,
    pulled_image: bool,
    copied_files: usize,
    fn init(): PipelineTrace;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, phase: PipelinePhase): !void;
    fn phaseCount(): usize;
}

export class PipelineRunner {
    client: &mut DockerClient,
    watchdog: &mut Watchdog,
    reuse_eval: ReuseEvaluator,
    pull_policy: PullPolicy,
    fn init(client: &mut DockerClient, watchdog: &mut Watchdog, pull_policy: PullPolicy): PipelineRunner;
    fn startWithTrace(_: auto, alloc: std.mem.Allocator, req: &mut ContainerRequest, http_probe: HttpProbeResponse?, trace: &mut PipelineTrace): !Container;
}

export class SystemVersion {
    version: []u8,
    api_version: []u8,
    min_api_version: []u8,
    git_commit: []u8,
    go_version: []u8,
    os_name: []u8,
    arch: []u8,
    kernel_version: []u8,
    fn initDefault(alloc: std.mem.Allocator): !SystemVersion;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class SystemInfo {
    id: []u8,
    containers: i64,
    containers_running: i64,
    containers_paused: i64,
    containers_stopped: i64,
    images: i64,
    driver: []u8,
    ncpu: i64,
    mem_total: i64,
    server_version: []u8,
    cgroup_version: []u8,
    fn initDefault(alloc: std.mem.Allocator): !SystemInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class ImageSummary {
    id: []u8,
    repo_tags: std.ArrayList([]u8),
    repo_digests: std.ArrayList([]u8),
    created: i64,
    size: i64,
    shared_size: i64,
    containers: i64,
    fn init(alloc: std.mem.Allocator, id: &[]u8, tag: &[]u8, size: i64): !ImageSummary;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn hasTag(tag: &[]u8): bool;
}

export class ImageInspect {
    id: []u8,
    repo_tags: std.ArrayList([]u8),
    architecture: []u8,
    os_name: []u8,
    size: i64,
    exposed_ports: std.ArrayList([]u8),
    env: std.ArrayList(StringKV),
    cmd: std.ArrayList([]u8),
    entrypoint: std.ArrayList([]u8),
    working_dir: []u8,
    labels: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, id: &[]u8): !ImageInspect;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VolumeInfo {
    name: []u8,
    driver: []u8,
    mountpoint: []u8,
    scope: []u8,
    labels: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, name: &[]u8): !VolumeInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export class IpamPoolConfig {
    subnet: []u8,
    gateway: []u8,
    ip_range: []u8,
    fn init(alloc: std.mem.Allocator, subnet: &[]u8, gateway: &[]u8): !IpamPoolConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NetworkInspect {
    id: []u8,
    name: []u8,
    driver: []u8,
    scope: []u8,
    enable_ipv6: bool,
    internal: bool,
    attachable: bool,
    ipam_pools: std.ArrayList(IpamPoolConfig),
    labels: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, id: &[]u8, name: &[]u8, driver: &[]u8): !NetworkInspect;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addIpamPool(_: auto, alloc: std.mem.Allocator, subnet: &[]u8, gateway: &[]u8): !void;
}

export class StreamProgressEvent {
    id: []u8,
    status: []u8,
    stream: []u8,
    error_msg: ([]u8)?,
    current_bytes: u64,
    total_bytes: u64,
    fn pullStatus(alloc: std.mem.Allocator, layer_id: &[]u8, status: &[]u8, cur: u64, total: u64): !StreamProgressEvent;
    fn buildStream(alloc: std.mem.Allocator, line: &[]u8): !StreamProgressEvent;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn progressPercent(): f64;
    fn isError(): bool;
}

export class ContainerStatsSnapshot {
    cpu_total_usage_ns: u64,
    system_cpu_usage_ns: u64,
    online_cpus: u32,
    memory_usage_bytes: u64,
    memory_limit_bytes: u64,
    rx_bytes: u64,
    tx_bytes: u64,
    pids_current: u64,
    fn memoryPercent(): f64;
    fn cpuPercentDelta(prev: ContainerStatsSnapshot): f64;
}

export enum DockerEventType {
    Container,
    Image,
    Network,
    Volume,
    Daemon
}

export class DockerEventMessage {
    event_type: DockerEventType,
    action: []u8,
    actor_id: []u8,
    time_secs: i64,
    time_nano: i64,
    fn init(alloc: std.mem.Allocator, etype: DockerEventType, action: &[]u8, actor_id: &[]u8, ts_secs: i64): !DockerEventMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedOciImage {
    registry: []u8,
    repository: []u8,
    tag: []u8,
    digest: ([]u8)?,
    fn parse(alloc: std.mem.Allocator, raw: &[]u8): !ParsedOciImage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isDockerHub(): bool;
    fn formatCanonical(alloc: std.mem.Allocator): ![]u8;
}

export class RegistryCredential {
    server_address: []u8,
    username: []u8,
    password: []u8,
    identity_token: ([]u8)?,
    fn init(alloc: std.mem.Allocator, server: &[]u8, user: &[]u8, pass: &[]u8): !RegistryCredential;
    fn fromBasicAuthBase64(alloc: std.mem.Allocator, server: &[]u8, b64_auth: &[]u8): !RegistryCredential;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn encodeXRegistryAuthHeader(alloc: std.mem.Allocator): ![]u8;
}

export class RegistryAuthStore {
    entries: std.ArrayList(RegistryCredential),
    creds_store: ([]u8)?,
    fn init(): RegistryAuthStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addCredential(_: auto, alloc: std.mem.Allocator, cred: RegistryCredential): !void;
    fn setCredsStore(_: auto, alloc: std.mem.Allocator, store: &[]u8): !void;
    fn lookup(registry: &[]u8): RegistryCredential?;
    fn count(): usize;
}

export class HealthLogEntry {
    exit_code: i64,
    output: []u8,
    start_ms: i64,
    end_ms: i64,
    fn init(alloc: std.mem.Allocator, exit_code: i64, output: &[]u8, start_ms: i64, end_ms: i64): !HealthLogEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn durationMs(): i64;
}

export class ContainerHealthState {
    status: HealthStatus,
    failing_streak: u32,
    log: std.ArrayList(HealthLogEntry),
    fn init(status: HealthStatus): ContainerHealthState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn recordProbe(_: auto, alloc: std.mem.Allocator, exit_code: i64, output: &[]u8, start_ms: i64, end_ms: i64, max_retries: u32): !void;
}

export class EndpointNetworkInfo {
    network_name: []u8,
    network_id: []u8,
    ip_address: []u8,
    gateway: []u8,
    mac_address: []u8,
    aliases: std.ArrayList([]u8),
    fn init(alloc: std.mem.Allocator, net_name: &[]u8, net_id: &[]u8, ip: &[]u8, gw: &[]u8): !EndpointNetworkInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addAlias(_: auto, alloc: std.mem.Allocator, alias: &[]u8): !void;
}

export class ContainerInspectSnapshot {
    id: []u8,
    name: []u8,
    image_ref: []u8,
    status: ContainerStatus,
    running: bool,
    paused: bool,
    restarting: bool,
    oom_killed: bool,
    pid: i64,
    exit_code: i64,
    health: ContainerHealthState,
    bridge_ip: []u8,
    ports: Ports,
    networks: std.ArrayList(EndpointNetworkInfo),
    env_vars: std.ArrayList(StringKV),
    labels: std.ArrayList(StringKV),
    fn fromRecord(alloc: std.mem.Allocator, rec: &mut ContainerRecord): !ContainerInspectSnapshot;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn getLabel(key: &[]u8): (&[]u8)?;
    fn getEnv(key: &[]u8): (&[]u8)?;
    fn networkIp(network_name: &[]u8): (&[]u8)?;
    fn toJson(alloc: std.mem.Allocator): ![]u8;
}

export fn wildcardMatch(pattern: &[]u8, text: &[]u8): bool;
export fn matchAnyLogLine(pattern: &[]u8, log_bytes: &[]u8): bool;
export class PatternLogWaitStrategy {
    source: LogSource,
    pattern: []u8,
    min_matches: usize,
    fn init(alloc: std.mem.Allocator, source: LogSource, pattern: &[]u8): !PatternLogWaitStrategy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withMinMatches(_: auto, n: usize): &mut PatternLogWaitStrategy;
    fn isSatisfied(stream: LogStream): bool;
}

export enum CompositeWaitMode {
    All,
    Any
}

export class WaitEvaluationContext {
    logs: &LogStream,
    health: HealthStatus,
    exit_code: i64?,
    http_probe: HttpProbeResponse?,
}

export class WaitEvaluationReport {
    satisfied: bool,
    passed_count: usize,
    total_count: usize,
    first_failed_index: usize?,
}

export class CompositeWaitStrategy {
    mode: CompositeWaitMode,
    conditions: std.ArrayList(WaitFor),
    fn all(): CompositeWaitStrategy;
    fn any(): CompositeWaitStrategy;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, cond: WaitFor): !void;
    fn len(): usize;
    fn evaluate(ctx: WaitEvaluationContext): WaitEvaluationReport;
}

export fn stripAnsiCodes(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export class SyncLogReader {
    data: &[]u8,
    pos: usize,
    lines_read: usize,
    fn init(data: &[]u8): SyncLogReader;
    fn isEof(): bool;
    fn remaining(): usize;
    fn nextLine(_: auto): (&[]u8)?;
    fn readChunk(_: auto, dst: []u8): usize;
    fn reset(_: auto);
}

export class RingLogBuffer {
    lines: std.ArrayList([]u8),
    max_lines: usize,
    evicted_count: u64,
    fn init(max_lines: usize): RingLogBuffer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, line: &[]u8): !void;
    fn len(): usize;
    fn evictedCount(): u64;
    fn latest(): (&[]u8)?;
    fn joinAll(alloc: std.mem.Allocator): ![]u8;
}

export enum DropActionKind {
    RemoveContainer,
    RemoveNetwork,
    RemoveVolume
}

export class DeferredDropTask {
    kind: DropActionKind,
    resource_id: []u8,
    force: bool,
    fn init(alloc: std.mem.Allocator, kind: DropActionKind, id: &[]u8, force: bool): !DeferredDropTask;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class AsyncDropQueue {
    tasks: std.ArrayList(DeferredDropTask),
    executed_count: u64,
    fn init(): AsyncDropQueue;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn enqueue(_: auto, alloc: std.mem.Allocator, kind: DropActionKind, resource_id: &[]u8, force: bool): !void;
    fn popLifo(_: auto): DeferredDropTask?;
    fn pendingCount(): usize;
    fn executedCount(): u64;
}

export class DockerCliCommand {
    args: std.ArrayList([]u8),
    fn init(): DockerCliCommand;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn push(_: auto, alloc: std.mem.Allocator, arg: &[]u8): !void;
    fn pushFlag(_: auto, alloc: std.mem.Allocator, flag: &[]u8, val: &[]u8): !void;
    fn len(): usize;
    fn formatShellString(alloc: std.mem.Allocator): ![]u8;
}

export class DockerCliBuilder {
    fn buildRunCommand(alloc: std.mem.Allocator, req: &mut ContainerRequest): !DockerCliCommand;
    fn buildBuildCommand(alloc: std.mem.Allocator, tag: &[]u8, context_dir: &[]u8, opts: &mut BuildImageOptions): !DockerCliCommand;
    fn buildExecCommand(alloc: std.mem.Allocator, container_id: &[]u8, exec_cmd: &mut ExecCommand): !DockerCliCommand;
    fn buildNetworkCreateCommand(alloc: std.mem.Allocator, opts: &mut NetworkCreateOptions): !DockerCliCommand;
}

export fn appendJsonString(buf: &mut std.ArrayList(u8), alloc: std.mem.Allocator, s: &[]u8): !void;
export fn unescapeJsonString(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export enum JsonTokenKind {
    LBrace,
    RBrace,
    LBracket,
    RBracket,
    Colon,
    Comma,
    String,
    Number,
    True,
    False,
    Null,
    Eof
}

export class JsonToken {
    kind: JsonTokenKind,
    slice: &[]u8,
}

export class JsonScanner {
    src: &[]u8,
    pos: usize,
    fn init(src: &[]u8): JsonScanner;
    fn skipWs(_: auto);
    fn nextToken(_: auto): !JsonToken;
    fn skipValue(_: auto, first: JsonToken): !void;
}

export fn jsonExtractString(alloc: std.mem.Allocator, json: &[]u8, field_name: &[]u8): !([]u8)?;
export fn jsonExtractI64(json: &[]u8, field_name: &[]u8): !i64?;
export fn jsonExtractBool(json: &[]u8, field_name: &[]u8): !bool?;
export class ContainerCreateResponse {
    id: []u8,
    warning_count: usize,
    fn parseJson(alloc: std.mem.Allocator, json: &[]u8): !ContainerCreateResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class JsonObjectBuilder {
    buf: std.ArrayList(u8),
    field_count: usize,
    fn init(alloc: std.mem.Allocator): !JsonObjectBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeKey(_: auto, alloc: std.mem.Allocator, key: &[]u8): !void;
    fn putString(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn putI64(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: i64): !void;
    fn putBool(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: bool): !void;
    fn finish(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export enum ExecState {
    Created,
    Running,
    Completed,
    Failed
}

export class ExecInspectResult {
    exec_id: []u8,
    container_id: []u8,
    running: bool,
    exit_code: i64?,
    pid: i64,
    fn init(alloc: std.mem.Allocator, exec_id: &[]u8, container_id: &[]u8, running: bool, exit_code: i64?): !ExecInspectResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExecSession {
    exec_id: []u8,
    container_id: []u8,
    state: ExecState,
    exit_code: i64?,
    output: LogStream,
    fn init(alloc: std.mem.Allocator, exec_id: &[]u8, container_id: &[]u8): !ExecSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn markStarted(_: auto);
    fn feedStdout(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn feedStderr(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn feedMultiplexedBytes(_: auto, alloc: std.mem.Allocator, raw: &[]u8): !void;
    fn markCompleted(_: auto, exit_code: i64);
    fn inspect(alloc: std.mem.Allocator): !ExecInspectResult;
    fn isReady(cond: CmdWaitFor): bool;
    fn intoResult(alloc: std.mem.Allocator): !ExecResult;
}

export class Ipv4Cidr {
    network_u32: u32,
    prefix_len: u8,
    next_host_offset: u32,
    fn parse(spec: &[]u8): !Ipv4Cidr;
    fn gatewayIp(alloc: std.mem.Allocator): ![]u8;
    fn allocateNextIp(_: auto, alloc: std.mem.Allocator): ![]u8;
    fn containsIp(ip_u32: u32): bool;
}

export class DnsAliasEntry {
    network_name: []u8,
    alias: []u8,
    container_id: []u8,
    ip_address: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NetworkDnsTable {
    entries: std.ArrayList(DnsAliasEntry),
    fn init(): NetworkDnsTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerAlias(_: auto, alloc: std.mem.Allocator, net_name: &[]u8, alias: &[]u8, cid: &[]u8, ip: &[]u8): !void;
    fn resolve(net_name: &[]u8, alias: &[]u8): (&[]u8)?;
    fn removeContainer(_: auto, alloc: std.mem.Allocator, cid: &[]u8): usize;
    fn count(): usize;
}

export class EphemeralPortAllocator {
    range_start: u16,
    range_end: u16,
    cursor: u16,
    allocated: std.ArrayList(u16),
    fn init(start: u16, end: u16): EphemeralPortAllocator;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isAllocated(port: u16): bool;
    fn reserve(_: auto, alloc: std.mem.Allocator, port: u16): !void;
    fn allocate(_: auto, alloc: std.mem.Allocator): !u16;
    fn release(_: auto, port: u16): bool;
    fn activeCount(): usize;
}

export class ContainerFilter {
    status: ContainerStatus?,
    image_prefix: (&[]u8)?,
    label_key: (&[]u8)?,
    label_value: (&[]u8)?,
    fn all(): ContainerFilter;
    fn withStatus(_: auto, st: ContainerStatus): &mut ContainerFilter;
    fn withImagePrefix(_: auto, pfx: &[]u8): &mut ContainerFilter;
    fn withLabel(_: auto, key: &[]u8, val: &[]u8): &mut ContainerFilter;
    fn matches(rec: &ContainerRecord): bool;
}

export fn listMatchingContainers(alloc: std.mem.Allocator, client: &DockerClient, filter: ContainerFilter): !std.ArrayList([]u8);
export enum DockerfileInstructionKind {
    From,
    Arg,
    Env,
    Expose,
    Workdir,
    User,
    Copy,
    Add,
    Run,
    Entrypoint,
    Cmd,
    Label,
    Healthcheck,
    Unknown
}

export class DockerfileInstruction {
    kind: DockerfileInstructionKind,
    line_no: usize,
    argument: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildStage {
    base_image: []u8,
    alias: ([]u8)?,
    exposed_ports: std.ArrayList(ContainerPort),
    env_vars: std.ArrayList(StringKV),
    workdir: ([]u8)?,
    user: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedDockerfile {
    instructions: std.ArrayList(DockerfileInstruction),
    stages: std.ArrayList(BuildStage),
    args: std.ArrayList(StringKV),
    fn parse(alloc: std.mem.Allocator, content: &[]u8): !ParsedDockerfile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn stageCount(): usize;
    fn instructionCount(): usize;
    fn findStageByAlias(alias: &[]u8): usize?;
}

export fn expandComposeTemplate(alloc: std.mem.Allocator, input: &[]u8, env_vars: &[]StringKV): ![]u8;
export class ComposeOrchestrator {
    client: &mut DockerClient,
    fn init(client: &mut DockerClient): ComposeOrchestrator;
    fn upFromYaml(_: auto, alloc: std.mem.Allocator, project_name: &[]u8, yaml: &[]u8, env_overrides: &[]StringKV): !ComposeStack;
}

export enum DockerTlsMode {
    Disabled,
    ServerVerify,
    MutualTls
}

export class DockerTlsConfig {
    mode: DockerTlsMode,
    ca_cert_path: ([]u8)?,
    client_cert_path: ([]u8)?,
    client_key_path: ([]u8)?,
    fn disabled(): DockerTlsConfig;
    fn fromCertDir(alloc: std.mem.Allocator, cert_dir: &[]u8, mutual: bool): !DockerTlsConfig;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isEnabled(): bool;
    fn isMutual(): bool;
    fn isValidPemCertificate(pem: &[]u8): bool;
    fn isValidPemPrivateKey(pem: &[]u8): bool;
}

export enum DiagnosticLevel {
    Info,
    Warn,
    Error
}

export class DiagnosticEntry {
    level: DiagnosticLevel,
    timestamp_ms: i64,
    container_id: []u8,
    message: []u8,
    fn init(alloc: std.mem.Allocator, lvl: DiagnosticLevel, ts_ms: i64, cid: &[]u8, msg: &[]u8): !DiagnosticEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DiagnosticRecorder {
    entries: std.ArrayList(DiagnosticEntry),
    containers_started: u64,
    containers_failed: u64,
    total_startup_ms: u64,
    fn init(): DiagnosticRecorder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn record(_: auto, alloc: std.mem.Allocator, lvl: DiagnosticLevel, ts_ms: i64, cid: &[]u8, msg: &[]u8): !void;
    fn recordStartupSuccess(_: auto, duration_ms: u64);
    fn recordStartupFailure(_: auto);
    fn averageStartupMs(): u64;
    fn entryCount(): usize;
    fn formatFailureReport(alloc: std.mem.Allocator, client: &mut DockerClient, container_id: &[]u8): ![]u8;
}

export enum ConfigSourceTier {
    Default = 0,
    PropertiesFile = 1,
    DockerContext = 2,
    EnvironmentVar = 3,
    ExplicitOverride = 4
}

export class ProvenanceEntry {
    key: []u8,
    value: []u8,
    tier: ConfigSourceTier,
    fn init(alloc: std.mem.Allocator, key: &[]u8, val: &[]u8, tier: ConfigSourceTier): !ProvenanceEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EnvMap {
    vars: std.ArrayList(StringKV),
    fn init(): EnvMap;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn getBool(key: &[]u8): bool?;
    fn getU64(key: &[]u8): u64?;
    fn remove(_: auto, alloc: std.mem.Allocator, key: &[]u8): bool;
    fn len(): usize;
}

export class DockerContextMeta {
    name: []u8,
    host: []u8,
    skip_tls_verify: bool,
    fn parseJson(alloc: std.mem.Allocator, json: &[]u8): !DockerContextMeta;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LayeredConfigResolver {
    entries: std.ArrayList(ProvenanceEntry),
    fn init(): LayeredConfigResolver;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn put(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8, tier: ConfigSourceTier): !void;
    fn loadEnv(_: auto, alloc: std.mem.Allocator, env: &EnvMap): !void;
    fn loadContext(_: auto, alloc: std.mem.Allocator, ctx: &DockerContextMeta): !void;
    fn getEffective(key: &[]u8): (&[]u8)?;
    fn getSourceTier(key: &[]u8): ConfigSourceTier?;
    fn buildConfig(alloc: std.mem.Allocator): !TcConfig;
}

export enum DockerHttpMethod {
    Get,
    Post,
    Put,
    Delete,
    Head
}

export class DockerHttpRequest {
    method: DockerHttpMethod,
    path: []u8,
    host_header: []u8,
    content_type: []u8,
    headers: std.ArrayList(StringKV),
    body: []u8,
    fn init(alloc: std.mem.Allocator, method: DockerHttpMethod, path: &[]u8): !DockerHttpRequest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setBody(_: auto, alloc: std.mem.Allocator, body: &[]u8): !void;
    fn setContentType(_: auto, alloc: std.mem.Allocator, ct: &[]u8): !void;
    fn addHeader(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn encodeWire(alloc: std.mem.Allocator): ![]u8;
}

export fn classifyDockerHttpStatus(status: u16, fallback: ClientErrorKind): ClientErrorKind?;
export fn decodeDockerHttpResponse(alloc: std.mem.Allocator, raw: &[]u8): !ParsedHttpResponse;
export class CachedImage {
    canonical_ref: []u8,
    digest: []u8,
    platform: []u8,
    size_bytes: u64,
    pull_count: u64,
    fn init(alloc: std.mem.Allocator, canonical_ref: &[]u8, digest: &[]u8, platform: &[]u8, size: u64): !CachedImage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum PullDecision {
    UseCached,
    PullRequired,
    RejectMissing
}

export class LocalImageStore {
    images: std.ArrayList(CachedImage),
    hub_mirror_prefix: ([]u8)?,
    default_platform: []u8,
    fn init(alloc: std.mem.Allocator, default_platform: &[]u8): !LocalImageStore;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setHubMirror(_: auto, alloc: std.mem.Allocator, prefix: &[]u8): !void;
    fn resolveEffectiveRef(alloc: std.mem.Allocator, raw_ref: &[]u8): ![]u8;
    fn recordImage(_: auto, alloc: std.mem.Allocator, raw_ref: &[]u8, digest: &[]u8, platform: (&[]u8)?, size: u64): !void;
    fn contains(alloc: std.mem.Allocator, raw_ref: &[]u8, platform: (&[]u8)?): !bool;
    fn evaluatePull(alloc: std.mem.Allocator, raw_ref: &[]u8, platform: (&[]u8)?, policy: PullPolicy): !PullDecision;
    fn totalCachedBytes(): u64;
    fn count(): usize;
}

export class LifecycleTransition {
    from_state: ContainerStatus,
    to_state: ContainerStatus,
    at_ms: i64,
    reason: []u8,
    fn init(alloc: std.mem.Allocator, from_state: ContainerStatus, to_state: ContainerStatus, at_ms: i64, reason: &[]u8): !LifecycleTransition;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LifecycleStateMachine {
    current: ContainerStatus,
    restart_count: u32,
    max_restarts: u32,
    history: std.ArrayList(LifecycleTransition),
    fn init(max_restarts: u32): LifecycleStateMachine;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isLegalTransition(from_state: ContainerStatus, to_state: ContainerStatus): bool;
    fn transition(_: auto, alloc: std.mem.Allocator, to: ContainerStatus, at_ms: i64, reason: &[]u8): !void;
    fn canRestart(): bool;
    fn transitionCount(): usize;
}

export class ManagedVolume {
    name: []u8,
    driver: []u8,
    mountpoint: []u8,
    labels: std.ArrayList(StringKV),
    attached_containers: std.ArrayList([]u8),
    created_by_tc: bool,
    fn init(alloc: std.mem.Allocator, name: &[]u8, driver: &[]u8): !ManagedVolume;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn attach(_: auto, alloc: std.mem.Allocator, cid: &[]u8): !void;
    fn detach(_: auto, alloc: std.mem.Allocator, cid: &[]u8): bool;
    fn isUnused(): bool;
}

export class VolumeRegistry {
    volumes: std.ArrayList(ManagedVolume),
    fn init(): VolumeRegistry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn createVolume(_: auto, alloc: std.mem.Allocator, name: &[]u8, driver: &[]u8): !void;
    fn find(_: auto, name: &[]u8): (&mut ManagedVolume)?;
    fn attachContainer(_: auto, alloc: std.mem.Allocator, vol_name: &[]u8, cid: &[]u8): !void;
    fn detachContainerEverywhere(_: auto, alloc: std.mem.Allocator, cid: &[]u8);
    fn pruneUnused(_: auto, alloc: std.mem.Allocator): usize;
    fn count(): usize;
}

export class PortForwardRule {
    host_port: u16,
    internal_port: u16,
    target_host: []u8,
    fn init(alloc: std.mem.Allocator, host_port: u16, internal_port: u16): !PortForwardRule;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn toSocatRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class HostPortExposer {
    rules: std.ArrayList(PortForwardRule),
    fn init(): HostPortExposer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn exposeHostPort(_: auto, alloc: std.mem.Allocator, host_port: u16): !void;
    fn isExposed(host_port: u16): bool;
    fn ruleCount(): usize;
    fn injectInternalHostMapping(alloc: std.mem.Allocator, req: &mut ContainerRequest): !void;
}

export class DockerApiVersion {
    major: u16,
    minor: u16,
    fn parse(raw: &[]u8): !DockerApiVersion;
    fn isAtLeast(maj: u16, min: u16): bool;
    fn supportsMountTmpfsOptions(): bool;
    fn supportsCgroupnsMode(): bool;
    fn supportsHealthStartInterval(): bool;
    fn formatTag(alloc: std.mem.Allocator): ![]u8;
}

export fn negotiateApiVersion(client_max: DockerApiVersion, daemon_max: DockerApiVersion, daemon_min: DockerApiVersion): !DockerApiVersion;
export class DockerConnectionInfo {
    endpoint: DockerEndpoint,
    tls: DockerTlsConfig,
    api_version: DockerApiVersion,
    connect_timeout_ms: u64,
    request_timeout_ms: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isSecure(): bool;
}

export class ClientFactory {
    connect_timeout_ms: u64,
    request_timeout_ms: u64,
    api_version: DockerApiVersion,
    fn init(): ClientFactory;
    fn withConnectTimeoutMs(_: auto, ms: u64): &mut ClientFactory;
    fn withRequestTimeoutMs(_: auto, ms: u64): &mut ClientFactory;
    fn withApiVersion(_: auto, ver: DockerApiVersion): &mut ClientFactory;
    fn resolveConnection(alloc: std.mem.Allocator, cfg: &TcConfig): !DockerConnectionInfo;
    fn createClient(alloc: std.mem.Allocator, session_id: &[]u8): !DockerClient;
}

export class ImageRequestBuilder {
    alloc: std.mem.Allocator,
    req: ContainerRequest,
    fn init(alloc: std.mem.Allocator, name: &[]u8, tag: &[]u8): !ImageRequestBuilder;
    fn fromRef(alloc: std.mem.Allocator, full_ref: &[]u8): !ImageRequestBuilder;
    fn deinit(_: auto);
    fn withTag(_: auto, tag: &[]u8): !&mut ImageRequestBuilder;
    fn withContainerName(_: auto, name: &[]u8): !&mut ImageRequestBuilder;
    fn withHostname(_: auto, hostname: &[]u8): !&mut ImageRequestBuilder;
    fn withEntrypoint(_: auto, ep: &[]u8): !&mut ImageRequestBuilder;
    fn withUser(_: auto, user: &[]u8): !&mut ImageRequestBuilder;
    fn withWorkingDir(_: auto, dir: &[]u8): !&mut ImageRequestBuilder;
    fn withPlatform(_: auto, plat: &[]u8): !&mut ImageRequestBuilder;
    fn withNetwork(_: auto, net: &[]u8): !&mut ImageRequestBuilder;
    fn withEnvVar(_: auto, key: &[]u8, val: &[]u8): !&mut ImageRequestBuilder;
    fn withLabel(_: auto, key: &[]u8, val: &[]u8): !&mut ImageRequestBuilder;
    fn withCmdArg(_: auto, arg: &[]u8): !&mut ImageRequestBuilder;
    fn withCmd(_: auto, args: &[]&[]u8): !&mut ImageRequestBuilder;
    fn withExposedPort(_: auto, port: ContainerPort): !&mut ImageRequestBuilder;
    fn withMappedPort(_: auto, host_port: u16, container_port: ContainerPort): !&mut ImageRequestBuilder;
    fn withBindMount(_: auto, host_path: &[]u8, container_path: &[]u8): !&mut ImageRequestBuilder;
    fn withVolumeMount(_: auto, vol_name: &[]u8, container_path: &[]u8): !&mut ImageRequestBuilder;
    fn withTmpfsMount(_: auto, container_path: &[]u8): !&mut ImageRequestBuilder;
    fn withHostGateway(_: auto, hostname: &[]u8): !&mut ImageRequestBuilder;
    fn withCopyToData(_: auto, data: &[]u8, target_path: &[]u8): !&mut ImageRequestBuilder;
    fn withWaitFor(_: auto, cond: WaitFor): !&mut ImageRequestBuilder;
    fn withWaitStdout(_: auto, msg: &[]u8): !&mut ImageRequestBuilder;
    fn withWaitStderr(_: auto, msg: &[]u8): !&mut ImageRequestBuilder;
    fn withCapAdd(_: auto, cap: &[]u8): !&mut ImageRequestBuilder;
    fn withUlimit(_: auto, name: &[]u8, soft: i64, hard: i64): !&mut ImageRequestBuilder;
    fn withPrivileged(_: auto, is_priv: bool): &mut ImageRequestBuilder;
    fn withShmSize(_: auto, bytes: u64): &mut ImageRequestBuilder;
    fn withReuse(_: auto, reuse: ReuseDirective): &mut ImageRequestBuilder;
    fn withStartupTimeoutMs(_: auto, ms: u64): &mut ImageRequestBuilder;
    fn withCgroupnsMode(_: auto, mode: CgroupnsMode): &mut ImageRequestBuilder;
    fn withHealthcheck(_: auto, hc: Healthcheck): &mut ImageRequestBuilder;
    fn build(_: auto): ContainerRequest;
}

export class ShellExecHelper {
    fn shCommand(alloc: std.mem.Allocator, script: &[]u8): !ExecCommand;
    fn bashCommand(alloc: std.mem.Allocator, script: &[]u8): !ExecCommand;
    fn expectExitZero(alloc: std.mem.Allocator, args: &[]&[]u8): !ExecCommand;
}

export class ExecBatchReport {
    total_commands: usize,
    succeeded: usize,
    failed_index: usize?,
    last_exit_code: i64,
    fn allSucceeded(): bool;
}

export class ExecBatchRunner {
    commands: std.ArrayList(ExecCommand),
    fn init(): ExecBatchRunner;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, cmd: ExecCommand): !void;
    fn runAll(_: auto, alloc: std.mem.Allocator, client: &mut DockerClient, container_id: &[]u8): !ExecBatchReport;
}

export class ComposePsEntry {
    id: []u8,
    name: []u8,
    service: []u8,
    state: []u8,
    health: []u8,
    fn parseJsonLine(alloc: std.mem.Allocator, line: &[]u8): !ComposePsEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isRunning(): bool;
    fn isHealthy(): bool;
}

export fn parseComposePsNdjson(alloc: std.mem.Allocator, ndjson: &[]u8): !std.ArrayList(ComposePsEntry);
export class ComposeClient {
    mode: ComposeMode,
    project_name: []u8,
    fn local(alloc: std.mem.Allocator, project_name: &[]u8): !ComposeClient;
    fn containerised(alloc: std.mem.Allocator, project_name: &[]u8): !ComposeClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn buildPsCommand(alloc: std.mem.Allocator): ![]u8;
}

export enum StopStrategy {
    Graceful,
    ForceKill
}

export class SessionSummary {
    session_id: &[]u8,
    total_containers: usize,
    running_containers: usize,
    healthy_containers: usize,
    tracked_by_watchdog: usize,
    managed_networks: usize,
    managed_volumes: usize,
}

export class TestSession {
    client: DockerClient,
    watchdog: Watchdog,
    volumes: VolumeRegistry,
    dns: NetworkDnsTable,
    stop_strategy: StopStrategy,
    fn init(alloc: std.mem.Allocator, session_id: &[]u8): !TestSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn withStopStrategy(_: auto, strat: StopStrategy): &mut TestSession;
    fn summarize(): SessionSummary;
    fn teardown(_: auto, alloc: std.mem.Allocator): usize;
}

export class HelloWorldImage {
    tag: &[]u8,
    fn init(): HelloWorldImage;
    fn withTag(tag: &[]u8): HelloWorldImage;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class AlpineImage {
    tag: &[]u8,
    shell_cmd: &[]u8,
    fn init(): AlpineImage;
    fn withCommand(cmd: &[]u8): AlpineImage;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class BusyboxImage {
    tag: &[]u8,
    args: &[]&[]u8,
    fn init(): BusyboxImage;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class NginxImage {
    tag: &[]u8,
    port: u16,
    fn init(): NginxImage;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export class HttpBinImage {
    tag: &[]u8,
    fn init(): HttpBinImage;
    fn toRequest(alloc: std.mem.Allocator): !ContainerRequest;
}

export fn parseDotEnv(alloc: std.mem.Allocator, content: &[]u8): !EnvMap;
export fn formatDotEnv(alloc: std.mem.Allocator, env: &EnvMap): ![]u8;
export class DockerIgnoreRule {
    pattern: []u8,
    negated: bool,
    dir_only: bool,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(path: &[]u8, is_dir: bool): bool;
}

export class DockerIgnoreMatcher {
    rules: std.ArrayList(DockerIgnoreRule),
    fn init(): DockerIgnoreMatcher;
    fn parse(alloc: std.mem.Allocator, content: &[]u8): !DockerIgnoreMatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn ruleCount(): usize;
    fn shouldIgnore(path: &[]u8, is_dir: bool): bool;
}

export class CapabilitySet {
    caps: std.ArrayList([]u8),
    fn dockerDefault(alloc: std.mem.Allocator): !CapabilitySet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn has(cap: &[]u8): bool;
    fn add(_: auto, alloc: std.mem.Allocator, cap: &[]u8): !void;
    fn drop(_: auto, alloc: std.mem.Allocator, cap: &[]u8);
    fn count(): usize;
}

export class DockerEventFilter {
    event_type: DockerEventType?,
    action: (&[]u8)?,
    actor_id: (&[]u8)?,
    since_secs: i64?,
    until_secs: i64?,
    fn all(): DockerEventFilter;
    fn withType(_: auto, etype: DockerEventType): &mut DockerEventFilter;
    fn withAction(_: auto, act: &[]u8): &mut DockerEventFilter;
    fn withActorId(_: auto, id: &[]u8): &mut DockerEventFilter;
    fn withTimeRange(_: auto, since: i64, until: i64): &mut DockerEventFilter;
    fn matches(ev: &DockerEventMessage): bool;
}

export class EventBusStats {
    total_published: u64,
    container_events: u64,
    image_events: u64,
    network_events: u64,
    volume_events: u64,
    evicted_events: u64,
}

export class DockerEventBus {
    events: std.ArrayList(DockerEventMessage),
    max_history: usize,
    stats: EventBusStats,
    fn init(max_history: usize): DockerEventBus;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn publish(_: auto, alloc: std.mem.Allocator, etype: DockerEventType, action: &[]u8, actor_id: &[]u8, ts_secs: i64): !void;
    fn countMatching(filter: DockerEventFilter): usize;
    fn latestActionForActor(actor_id: &[]u8): (&[]u8)?;
    fn len(): usize;
    fn clear(_: auto, alloc: std.mem.Allocator);
}

export fn parseMemoryBytes(raw: &[]u8): !u64;
export fn parseDurationMs(raw: &[]u8): !u64;
export fn formatByteSize(alloc: std.mem.Allocator, bytes: u64): ![]u8;
export fn validateResourceLimits(limits: ResourceLimits): !void;
export fn buildResourceLimitsFromStrings(memory_str: (&[]u8)?, cpus: f64?, pids_limit: i64?): !ResourceLimits;
export class OciPlatform {
    os_name: []u8,
    architecture: []u8,
    variant: ([]u8)?,
    fn parse(alloc: std.mem.Allocator, spec: &[]u8): !OciPlatform;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn matches(other: OciPlatform): bool;
    fn formatSpec(alloc: std.mem.Allocator): ![]u8;
}

export class OciDescriptor {
    media_type: []u8,
    digest: []u8,
    size: u64,
    platform: OciPlatform?,
    fn init(alloc: std.mem.Allocator, media_type: &[]u8, digest: &[]u8, size: u64): !OciDescriptor;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class OciManifest {
    schema_version: u32,
    media_type: []u8,
    config: OciDescriptor,
    layers: std.ArrayList(OciDescriptor),
    fn init(alloc: std.mem.Allocator, config_digest: &[]u8, config_size: u64): !OciManifest;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addLayer(_: auto, alloc: std.mem.Allocator, digest: &[]u8, size: u64): !void;
    fn totalCompressedSize(): u64;
    fn layerCount(): usize;
}

export class OciImageIndex {
    manifests: std.ArrayList(OciDescriptor),
    fn init(): OciImageIndex;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addManifest(_: auto, alloc: std.mem.Allocator, digest: &[]u8, size: u64, platform_spec: &[]u8): !void;
    fn selectForPlatform(target: OciPlatform): (&[]u8)?;
    fn manifestCount(): usize;
}

export enum FsChangeKind {
    Modified = 0,
    Added = 1,
    Deleted = 2
}

export class FsChangeEntry {
    path: []u8,
    kind: FsChangeKind,
    fn init(alloc: std.mem.Allocator, path: &[]u8, kind: FsChangeKind): !FsChangeEntry;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerRequestDiff {
    differences: std.ArrayList([]u8),
    fn compare(alloc: std.mem.Allocator, a: &mut ContainerRequest, b: &mut ContainerRequest): !ContainerRequestDiff;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn isIdentical(): bool;
    fn diffCount(): usize;
}

export class ServiceWaitSpec {
    service_name: []u8,
    wait_for: WaitFor,
    fn init(alloc: std.mem.Allocator, service_name: &[]u8, wait_for: WaitFor): !ServiceWaitSpec;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ComposeReadinessReport {
    total_checks: usize,
    ready_checks: usize,
    all_ready: bool,
}

export class ComposeReadinessChecker {
    specs: std.ArrayList(ServiceWaitSpec),
    fn init(): ComposeReadinessChecker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addWait(_: auto, alloc: std.mem.Allocator, service_name: &[]u8, wait_for: WaitFor): !void;
    fn checkAll(stack: &ComposeStack, http_probe: HttpProbeResponse?): !ComposeReadinessReport;
    fn count(): usize;
}

export class DaemonCapabilities {
    supports_buildkit: bool,
    supports_cgroup_v2: bool,
    supports_health_start_interval: bool,
    supports_tmpfs_options: bool,
    total_cpus: i64,
    total_memory_bytes: i64,
    fn fromSystem(ver: &SystemVersion, info: &SystemInfo): DaemonCapabilities;
    fn hasEnoughMemory(required_bytes: i64): bool;
    fn formatSummary(alloc: std.mem.Allocator): ![]u8;
}

export class LabelSet {
    items_list: std.ArrayList(StringKV),
    fn init(): LabelSet;
    fn defaultTestcontainers(alloc: std.mem.Allocator, session_id: &[]u8): !LabelSet;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn set(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn get(key: &[]u8): (&[]u8)?;
    fn contains(key: &[]u8): bool;
    fn len(): usize;
    fn toDockerFilterJson(alloc: std.mem.Allocator): ![]u8;
}

export fn parsePortMappingSpec(spec: &[]u8): !PortMapping;
export fn parseExposedPortList(alloc: std.mem.Allocator, list_spec: &[]u8): !std.ArrayList(ContainerPort);
export fn isValidContainerName(name: &[]u8): bool;
export fn isValidDockerResourceName(name: &[]u8): bool;
export fn generateScopedName(alloc: std.mem.Allocator, base: &[]u8, session_id: &[]u8, seq: u64): ![]u8;
export class ConnectionUriBuilder {
    scheme: []u8,
    username: ([]u8)?,
    password: ([]u8)?,
    host: []u8,
    port: u16,
    path: ([]u8)?,
    query_params: std.ArrayList(StringKV),
    fn init(alloc: std.mem.Allocator, scheme: &[]u8, host: &[]u8, port: u16): !ConnectionUriBuilder;
    fn fromContainer(alloc: std.mem.Allocator, scheme: &[]u8, container: &Container, container_port: ContainerPort): !ConnectionUriBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setCredentials(_: auto, alloc: std.mem.Allocator, user: &[]u8, pass: &[]u8): !void;
    fn setPath(_: auto, alloc: std.mem.Allocator, path: &[]u8): !void;
    fn addQueryParam(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: &[]u8): !void;
    fn build(alloc: std.mem.Allocator): ![]u8;
}

export class PsTableRow {
    short_id: []u8,
    image: []u8,
    status: []u8,
    name: []u8,
    bridge_ip: []u8,
    port_count: usize,
    fn fromRecord(alloc: std.mem.Allocator, rec: &ContainerRecord): !PsTableRow;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerPsTable {
    rows: std.ArrayList(PsTableRow),
    fn capture(alloc: std.mem.Allocator, client: &DockerClient): !ContainerPsTable;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn rowCount(): usize;
    fn formatTable(alloc: std.mem.Allocator): ![]u8;
}

export class RetryConfig {
    max_attempts: u32,
    base_delay_ms: u64,
    max_delay_ms: u64,
    exponential: bool,
    fn defaultRetry(): RetryConfig;
    fn delayForAttempt(attempt: u32): u64;
    fn totalMaxWaitMs(): u64;
}

export fn startWithRetry(alloc: std.mem.Allocator, client: &mut DockerClient, watchdog: &mut Watchdog, req: &mut ContainerRequest, retry: RetryConfig): !Container;
export fn validateContainerRequest(req: &ContainerRequest): !void;
export fn summarizeContainerRequest(alloc: std.mem.Allocator, req: &ContainerRequest): ![]u8;
export class TopologyNode {
    alias: []u8,
    container_id: []u8,
    ip_address: []u8,
    fn init(alloc: std.mem.Allocator, alias: &[]u8, cid: &[]u8, ip: &[]u8): !TopologyNode;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerTopology {
    network_name: []u8,
    cidr: Ipv4Cidr,
    dns: NetworkDnsTable,
    nodes: std.ArrayList(TopologyNode),
    client: &mut DockerClient,
    fn init(alloc: std.mem.Allocator, client: &mut DockerClient, network_name: &[]u8, subnet_cidr: &[]u8): !ContainerTopology;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addService(_: auto, alloc: std.mem.Allocator, alias: &[]u8, req: &mut ContainerRequest): !&[]u8;
    fn resolveAlias(alias: &[]u8): (&[]u8)?;
    fn nodeCount(): usize;
}

export enum HealthPollVerdict {
    StillStarting,
    Healthy,
    Unhealthy,
    TimedOut
}

export class HealthcheckPoller {
    start_period_ms: u64,
    interval_ms: u64,
    max_retries: u32,
    timeout_ms: u64,
    elapsed_ms: u64,
    consecutive_failures: u32,
    total_probes: u32,
    status: HealthStatus,
    fn fromHealthcheck(hc: &Healthcheck, startup_timeout_ms: u64): HealthcheckPoller;
    fn recordProbeResult(_: auto, probe_exit_code: i64, elapsed_ms: u64): HealthPollVerdict;
    fn isHealthy(): bool;
    fn isUnhealthy(): bool;
    fn probeCount(): u32;
    fn failureStreak(): u32;
    fn formatStatus(alloc: std.mem.Allocator): ![]u8;
    fn reset(_: auto);
    fn remainingTimeoutMs(): u64;
    fn inStartPeriod(): bool;
    fn nextPollAtMs(): u64;
}

export fn simulateHealthSequence(poller: &mut HealthcheckPoller, exit_codes: &[]i64): HealthPollVerdict;
