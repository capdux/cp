// Type definitions for CP

export class DockerCredentials {
    username: (&[]u8)?,
    password: (&[]u8)?,
    auth: (&[]u8)?,
    email: (&[]u8)?,
    serveraddress: (&[]u8)?,
    identitytoken: (&[]u8)?,
    registrytoken: (&[]u8)?,
    fn defaultValue(): DockerCredentials;
    fn withUserPass(username: &[]u8, password: &[]u8, serveraddress: (&[]u8)?): DockerCredentials;
    fn withIdentityToken(token: &[]u8, serveraddress: (&[]u8)?): DockerCredentials;
    fn withRegistryToken(token: &[]u8, serveraddress: (&[]u8)?): DockerCredentials;
    fn isEmpty(): bool;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
    fn encodeHeaderAlloc(alloc: std.mem.Allocator): ![]u8;
    fn computeBasicAuthAlloc(alloc: std.mem.Allocator): !([]u8)?;
}

export class RegistryCredentialEntry {
    registry: &[]u8,
    credentials: DockerCredentials,
}

export enum DockerCredentialsHeaderKind {
    None,
    Auth,
    Config
}

export class DockerCredentialsHeader {
    kind: DockerCredentialsHeaderKind,
    auth: DockerCredentials?,
    config: &[]RegistryCredentialEntry,
    fn none(): DockerCredentialsHeader;
    fn fromAuth(creds: DockerCredentials?): DockerCredentialsHeader;
    fn fromConfig(entries: &[]RegistryCredentialEntry): DockerCredentialsHeader;
    fn headerName(): (&[]u8)?;
    fn encodeValueAlloc(alloc: std.mem.Allocator): !([]u8)?;
}

export fn appendJsonEscaped(alloc: std.mem.Allocator, out: &mut std.ArrayList(u8), s: &[]u8): !void;
export fn base64UrlEncodeAlloc(alloc: std.mem.Allocator, payload: &[]u8): ![]u8;
export fn base64StandardEncodeAlloc(alloc: std.mem.Allocator, payload: &[]u8): ![]u8;
export class ObjectVersion {
    index: u64,
}

export class IdResponse {
    id: &[]u8,
}

export class DriverSpec {
    name: &[]u8,
    options: &[]StringPair,
}

export class ConfigSpec {
    name: (&[]u8)?,
    labels: &[]StringPair,
    data: (&[]u8)?,
    templating: DriverSpec?,
    fn init(name: &[]u8, data_b64: &[]u8): ConfigSpec;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class Config {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: ConfigSpec?,
}

export class ListConfigsOptions {
    filters: &[]FilterEntry,
    fn defaultOptions(): ListConfigsOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpdateConfigOptions {
    version: i64,
    fn init(version: i64): UpdateConfigOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListConfigsRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListConfigsOptions?): !BuildRequestResult;
export fn buildCreateConfigRequest(alloc: std.mem.Allocator, docker: &Docker, spec: ConfigSpec): !BuildRequestResult;
export fn buildCreateConfigFromBytesRequest(alloc: std.mem.Allocator, docker: &Docker, name: &[]u8, raw_data: &[]u8, labels: &[]StringPair): !BuildRequestResult;
export fn buildInspectConfigRequest(alloc: std.mem.Allocator, docker: &Docker, config_id: &[]u8): !BuildRequestResult;
export fn buildDeleteConfigRequest(alloc: std.mem.Allocator, docker: &Docker, config_id: &[]u8): !BuildRequestResult;
export fn buildUpdateConfigRequest(alloc: std.mem.Allocator, docker: &Docker, config_id: &[]u8, spec: ConfigSpec, options: UpdateConfigOptions): !BuildRequestResult;
export fn buildListContainersRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListContainersOptions?): !BuildRequestResult;
export fn buildCreateContainerRequest(alloc: std.mem.Allocator, docker: &Docker, options: CreateContainerOptions?, config: ContainerCreateBody): !BuildRequestResult;
export fn buildStartContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: StartContainerOptions?): !BuildRequestResult;
export fn buildStopContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: StopContainerOptions?): !BuildRequestResult;
export fn buildRemoveContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: RemoveContainerOptions?): !BuildRequestResult;
export fn buildWaitContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: WaitContainerOptions?): !BuildRequestResult;
export fn buildAttachContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: AttachContainerOptions?): !BuildRequestResult;
export fn buildAttachContainerWebsocketRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: AttachContainerOptions?): !BuildRequestResult;
export fn buildResizeContainerTtyRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: ResizeContainerTtyOptions): !BuildRequestResult;
export fn buildRestartContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: RestartContainerOptions?): !BuildRequestResult;
export fn buildInspectContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: InspectContainerOptions?): !BuildRequestResult;
export fn buildGetContainerArchiveInfoRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: ContainerArchiveInfoOptions): !BuildRequestResult;
export fn buildTopProcessesRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: TopOptions?): !BuildRequestResult;
export fn buildLogsRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: LogsOptions?): !BuildRequestResult;
export fn buildContainerChangesRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8): !BuildRequestResult;
export fn buildStatsRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: StatsOptions?): !BuildRequestResult;
export fn buildKillContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: KillContainerOptions?): !BuildRequestResult;
export fn buildUpdateContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, config: ContainerUpdateBody): !BuildRequestResult;
export fn buildRenameContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: RenameContainerOptions): !BuildRequestResult;
export fn buildPauseContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8): !BuildRequestResult;
export fn buildUnpauseContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8): !BuildRequestResult;
export fn buildPruneContainersRequest(alloc: std.mem.Allocator, docker: &Docker, options: PruneContainersOptions?): !BuildRequestResult;
export fn buildUploadToContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: UploadToContainerOptions, tar_payload: &[]u8): !BuildRequestResult;
export fn buildDownloadFromContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: DownloadFromContainerOptions): !BuildRequestResult;
export fn buildExportContainerRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8): !BuildRequestResult;
export fn buildCreateCheckpointRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: CreateCheckpointOptions): !BuildRequestResult;
export fn buildListCheckpointsRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, options: ListCheckpointsOptions?): !BuildRequestResult;
export fn buildDeleteCheckpointRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, checkpoint_id: &[]u8, options: DeleteCheckpointOptions?): !BuildRequestResult;
export class ListContainersOptionsBuilder {
    opts: ListContainersOptions,
    fn init(): ListContainersOptionsBuilder;
    fn all(val: bool): ListContainersOptionsBuilder;
    fn limit(val: i64): ListContainersOptionsBuilder;
    fn size(val: bool): ListContainersOptionsBuilder;
    fn filters(val: &[]FilterEntry): ListContainersOptionsBuilder;
    fn build(): ListContainersOptions;
}

export class CreateContainerOptionsBuilder {
    opts: CreateContainerOptions,
    fn init(): CreateContainerOptionsBuilder;
    fn name(val: &[]u8): CreateContainerOptionsBuilder;
    fn platform(val: &[]u8): CreateContainerOptionsBuilder;
    fn build(): CreateContainerOptions;
}

export class HostConfigBuilder {
    cfg: HostConfig,
    fn init(): HostConfigBuilder;
    fn binds(val: &[]&[]u8): HostConfigBuilder;
    fn networkMode(val: &[]u8): HostConfigBuilder;
    fn restartPolicy(name: &[]u8, max_retries: i64?): HostConfigBuilder;
    fn autoRemove(val: bool): HostConfigBuilder;
    fn privileged(val: bool): HostConfigBuilder;
    fn readonlyRootfs(val: bool): HostConfigBuilder;
    fn publishAllPorts(val: bool): HostConfigBuilder;
    fn memory(bytes: i64): HostConfigBuilder;
    fn memorySwap(bytes: i64): HostConfigBuilder;
    fn nanoCpus(val: i64): HostConfigBuilder;
    fn cpuShares(val: i64): HostConfigBuilder;
    fn pidsLimit(val: i64): HostConfigBuilder;
    fn shmSize(bytes: i64): HostConfigBuilder;
    fn runtime(val: &[]u8): HostConfigBuilder;
    fn initProcess(val: bool): HostConfigBuilder;
    fn extraHosts(val: &[]&[]u8): HostConfigBuilder;
    fn dns(val: &[]&[]u8): HostConfigBuilder;
    fn capAdd(val: &[]&[]u8): HostConfigBuilder;
    fn capDrop(val: &[]&[]u8): HostConfigBuilder;
    fn build(): HostConfig;
}

export class ContainerCreateBodyBuilder {
    body: ContainerCreateBody,
    fn init(): ContainerCreateBodyBuilder;
    fn image(val: &[]u8): ContainerCreateBodyBuilder;
    fn hostname(val: &[]u8): ContainerCreateBodyBuilder;
    fn user(val: &[]u8): ContainerCreateBodyBuilder;
    fn workingDir(val: &[]u8): ContainerCreateBodyBuilder;
    fn tty(val: bool): ContainerCreateBodyBuilder;
    fn openStdin(val: bool): ContainerCreateBodyBuilder;
    fn attachStdio(stdin_flag: bool, stdout_flag: bool, stderr_flag: bool): ContainerCreateBodyBuilder;
    fn cmd(val: &[]&[]u8): ContainerCreateBodyBuilder;
    fn entrypoint(val: &[]&[]u8): ContainerCreateBodyBuilder;
    fn env(val: &[]&[]u8): ContainerCreateBodyBuilder;
    fn labels(val: &[]StringPair): ContainerCreateBodyBuilder;
    fn stopSignal(val: &[]u8): ContainerCreateBodyBuilder;
    fn stopTimeout(secs: i64): ContainerCreateBodyBuilder;
    fn hostConfig(hc: HostConfig): ContainerCreateBodyBuilder;
    fn build(): ContainerCreateBody;
}

export class StopContainerOptionsBuilder {
    opts: StopContainerOptions,
    fn init(): StopContainerOptionsBuilder;
    fn signal(val: &[]u8): StopContainerOptionsBuilder;
    fn timeout(secs: i64): StopContainerOptionsBuilder;
    fn build(): StopContainerOptions;
}

export class RemoveContainerOptionsBuilder {
    opts: RemoveContainerOptions,
    fn init(): RemoveContainerOptionsBuilder;
    fn volumes(val: bool): RemoveContainerOptionsBuilder;
    fn force(val: bool): RemoveContainerOptionsBuilder;
    fn link(val: bool): RemoveContainerOptionsBuilder;
    fn build(): RemoveContainerOptions;
}

export class AttachContainerOptionsBuilder {
    opts: AttachContainerOptions,
    fn init(): AttachContainerOptionsBuilder;
    fn detachKeys(val: &[]u8): AttachContainerOptionsBuilder;
    fn logs(val: bool): AttachContainerOptionsBuilder;
    fn stream(val: bool): AttachContainerOptionsBuilder;
    fn stdin(val: bool): AttachContainerOptionsBuilder;
    fn stdout(val: bool): AttachContainerOptionsBuilder;
    fn stderr(val: bool): AttachContainerOptionsBuilder;
    fn build(): AttachContainerOptions;
}

export class LogsOptionsBuilder {
    opts: LogsOptions,
    fn init(): LogsOptionsBuilder;
    fn follow(val: bool): LogsOptionsBuilder;
    fn stdout(val: bool): LogsOptionsBuilder;
    fn stderr(val: bool): LogsOptionsBuilder;
    fn since(ts: i64): LogsOptionsBuilder;
    fn until(ts: i64): LogsOptionsBuilder;
    fn timestamps(val: bool): LogsOptionsBuilder;
    fn tail(val: &[]u8): LogsOptionsBuilder;
    fn build(): LogsOptions;
}

export class StatsOptionsBuilder {
    opts: StatsOptions,
    fn init(): StatsOptionsBuilder;
    fn stream(val: bool): StatsOptionsBuilder;
    fn oneShot(val: bool): StatsOptionsBuilder;
    fn build(): StatsOptions;
}

export class UploadToContainerOptionsBuilder {
    opts: UploadToContainerOptions,
    fn init(path: &[]u8): UploadToContainerOptionsBuilder;
    fn noOverwriteDirNonDir(val: bool): UploadToContainerOptionsBuilder;
    fn copyUidGid(val: bool): UploadToContainerOptionsBuilder;
    fn build(): UploadToContainerOptions;
}

export class CreateCheckpointOptionsBuilder {
    opts: CreateCheckpointOptions,
    fn init(checkpoint_id: &[]u8): CreateCheckpointOptionsBuilder;
    fn checkpointDir(val: &[]u8): CreateCheckpointOptionsBuilder;
    fn exit(val: bool): CreateCheckpointOptionsBuilder;
    fn build(): CreateCheckpointOptions;
}

export class PathStatResponse {
    name: &[]u8,
    size: u64,
    mode: u32,
    mtime: &[]u8,
    link_target: (&[]u8)?,
}

export class EndpointSettings {
    ip_address: (&[]u8)?,
    gateway: (&[]u8)?,
    mac_address: (&[]u8)?,
    network_id: (&[]u8)?,
    aliases: &[]&[]u8,
    driver_opts: &[]StringPair,
}

export class NamedEndpoint {
    network_name: &[]u8,
    settings: EndpointSettings,
}

export class NetworkingConfig {
    endpoints_config: &[]NamedEndpoint,
}

export enum StartContainerResult {
    Started,
    AlreadyStarted
}

export enum StopContainerResult {
    Stopped,
    AlreadyStopped
}

export class RestartPolicy {
    name: &[]u8,
    maximum_retry_count: i64?,
}

export class PortBinding {
    host_ip: (&[]u8)?,
    host_port: (&[]u8)?,
}

export class PortMapping {
    container_port: &[]u8,
    bindings: &[]PortBinding,
}

export class HostConfig {
    binds: &[]&[]u8,
    network_mode: (&[]u8)?,
    restart_policy: RestartPolicy?,
    auto_remove: bool?,
    privileged: bool?,
    readonly_rootfs: bool?,
    publish_all_ports: bool?,
    memory: i64?,
    memory_swap: i64?,
    nano_cpus: i64?,
    cpu_shares: i64?,
    cpu_period: i64?,
    cpu_quota: i64?,
    pids_limit: i64?,
    shm_size: i64?,
    runtime: (&[]u8)?,
    init: bool?,
    extra_hosts: &[]&[]u8,
    dns: &[]&[]u8,
    cap_add: &[]&[]u8,
    cap_drop: &[]&[]u8,
    port_bindings: &[]PortMapping,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ContainerCreateBody {
    hostname: (&[]u8)?,
    domainname: (&[]u8)?,
    user: (&[]u8)?,
    attach_stdin: bool?,
    attach_stdout: bool?,
    attach_stderr: bool?,
    tty: bool?,
    open_stdin: bool?,
    stdin_once: bool?,
    env: &[]&[]u8,
    cmd: &[]&[]u8,
    entrypoint: &[]&[]u8,
    image: (&[]u8)?,
    labels: &[]StringPair,
    working_dir: (&[]u8)?,
    network_disabled: bool?,
    stop_signal: (&[]u8)?,
    stop_timeout: i64?,
    host_config: HostConfig?,
    fn withImage(image: &[]u8): ContainerCreateBody;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ContainerUpdateBody {
    cpu_shares: i64?,
    memory: i64?,
    memory_swap: i64?,
    nano_cpus: i64?,
    cpu_period: i64?,
    cpu_quota: i64?,
    pids_limit: i64?,
    restart_policy: RestartPolicy?,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListContainersOptions {
    all: bool,
    limit: i64?,
    size: bool,
    filters: &[]FilterEntry,
    fn defaultOptions(): ListContainersOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CreateContainerOptions {
    name: (&[]u8)?,
    platform: (&[]u8)?,
    fn withName(name: &[]u8): CreateContainerOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class StartContainerOptions {
    detach_keys: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class StopContainerOptions {
    signal: (&[]u8)?,
    t: i64?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RemoveContainerOptions {
    v: bool,
    force: bool,
    link: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class WaitContainerOptions {
    condition: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class AttachContainerOptions {
    detach_keys: (&[]u8)?,
    logs: bool,
    stream: bool,
    stdin: bool,
    stdout: bool,
    stderr: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ResizeContainerTtyOptions {
    width: u16,
    height: u16,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RestartContainerOptions {
    signal: (&[]u8)?,
    t: i64?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class InspectContainerOptions {
    size: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ContainerArchiveInfoOptions {
    path: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TopOptions {
    ps_args: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LogsOptions {
    follow: bool,
    stdout: bool,
    stderr: bool,
    since: i64,
    until: i64,
    timestamps: bool,
    tail: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class StatsOptions {
    stream: bool,
    one_shot: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class KillContainerOptions {
    signal: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RenameContainerOptions {
    name: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PruneContainersOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UploadToContainerOptions {
    path: &[]u8,
    no_overwrite_dir_non_dir: bool,
    copy_uid_gid: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DownloadFromContainerOptions {
    path: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CreateCheckpointOptions {
    checkpoint_id: &[]u8,
    checkpoint_dir: (&[]u8)?,
    exit: bool,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListCheckpointsOptions {
    checkpoint_dir: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DeleteCheckpointOptions {
    checkpoint_dir: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class Checkpoint {
    name: &[]u8,
}

export class CpuUsageStats {
    total_usage: u64,
    usage_in_kernelmode: u64,
    usage_in_usermode: u64,
}

export class ThrottlingStats {
    periods: u64,
    throttled_periods: u64,
    throttled_time: u64,
}

export class CpuStats {
    cpu_usage: CpuUsageStats,
    system_cpu_usage: u64,
    online_cpus: u32,
    throttling_data: ThrottlingStats,
}

export class MemoryStats {
    usage: u64,
    max_usage: u64,
    limit: u64,
    cache: u64,
    failcnt: u64,
    fn workingSetBytes(): u64;
    fn usagePercent(): f64;
}

export class NetworkInterfaceStats {
    rx_bytes: u64,
    rx_packets: u64,
    rx_errors: u64,
    rx_dropped: u64,
    tx_bytes: u64,
    tx_packets: u64,
    tx_errors: u64,
    tx_dropped: u64,
}

export class PidsStats {
    current: u64,
    limit: u64,
}

export class ContainerStatsResponse {
    read: ([]u8)?,
    preread: ([]u8)?,
    id: ([]u8)?,
    name: ([]u8)?,
    num_procs: u32,
    cpu_stats: CpuStats,
    precpu_stats: CpuStats,
    memory_stats: MemoryStats,
    pids_stats: PidsStats,
    fn cpuPercent(): f64;
    fn memoryPercent(): f64;
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerStatsResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerSummary {
    id: ([]u8)?,
    image: ([]u8)?,
    image_id: ([]u8)?,
    command: ([]u8)?,
    created: i64,
    state: ([]u8)?,
    status: ([]u8)?,
    size_rw: i64?,
    size_root_fs: i64?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerSummary;
    fn shortId(): &[]u8;
    fn isRunning(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImageSummary {
    id: ([]u8)?,
    parent_id: ([]u8)?,
    created: i64,
    size: i64,
    shared_size: i64,
    containers: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ImageSummary;
    fn shortDigest(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class HistoryResponseItem {
    id: ([]u8)?,
    created: i64,
    created_by: ([]u8)?,
    size: i64,
    comment: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !HistoryResponseItem;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn formatByteSizeAlloc(alloc: std.mem.Allocator, bytes: u64): ![]u8;
export class DockerCliConfig {
    current_context: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DockerContextMeta {
    name: []u8,
    docker_host: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ResolveHostResult {
    ok: bool,
    host: []u8,
    err: BollardError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn homeDirAlloc(alloc: std.mem.Allocator): !([]u8)?;
export fn dockerConfigDirAlloc(alloc: std.mem.Allocator): !([]u8)?;
export fn extractJsonStringFieldAlloc(alloc: std.mem.Allocator, json_text: &[]u8, field_name: &[]u8): !([]u8)?;
export fn parseDockerCliConfig(alloc: std.mem.Allocator, json_text: &[]u8): !DockerCliConfig;
export fn parseContextMeta(alloc: std.mem.Allocator, json_text: &[]u8): !DockerContextMeta?;
export fn currentContextFromConfigDir(alloc: std.mem.Allocator, config_dir: &[]u8): !([]u8)?;
export fn currentContextFromConfig(alloc: std.mem.Allocator): !([]u8)?;
export fn lookupContextHostInDir(alloc: std.mem.Allocator, config_dir: &[]u8, name: &[]u8): !([]u8)?;
export fn lookupContextHost(alloc: std.mem.Allocator, name: &[]u8): !([]u8)?;
export fn hostForContextInDir(alloc: std.mem.Allocator, config_dir: (&[]u8)?, name: &[]u8, default_host: &[]u8): !ResolveHostResult;
export fn hostForContext(alloc: std.mem.Allocator, name: &[]u8, default_host: &[]u8): !ResolveHostResult;
export fn currentContextName(alloc: std.mem.Allocator): !([]u8)?;
export fn resolveHost(alloc: std.mem.Allocator, default_host: &[]u8): !ResolveHostResult;
export class DockerConnectResult {
    ok: bool,
    docker: Docker,
    err: BollardError,
}

export class Docker {
    transport_kind: TransportKind,
    client_type: ClientType,
    client_addr: []u8,
    client_timeout_secs: u64,
    version: ClientVersion?,
    tls_config: TlsConfig?,
    ssh_options: SshOptions?,
    custom_headers: std.ArrayList(CustomHeaderPair),
    negotiated: bool,
    fn emptyClient(): Docker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn defaultCertPathAlloc(alloc: std.mem.Allocator): !([]u8)?;
    fn stripHostPrefix(addr: &[]u8): &[]u8;
    fn connectWithHttpDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithHttp(alloc: std.mem.Allocator, addr: &[]u8, timeout_secs: u64, client_version: ClientVersion): !DockerConnectResult;
    fn connectWithHttpInternal(alloc: std.mem.Allocator, addr: &[]u8, timeout_secs: u64, client_version: ClientVersion?): !DockerConnectResult;
    fn connectWithSsl(alloc: std.mem.Allocator, addr: &[]u8, ssl_key: &[]u8, ssl_cert: &[]u8, ssl_ca: &[]u8, timeout_secs: u64, client_version: ClientVersion?): !DockerConnectResult;
    fn connectWithUnixDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithUnix(alloc: std.mem.Allocator, path: &[]u8, timeout_secs: u64, client_version: ClientVersion): !DockerConnectResult;
    fn connectWithUnixInternal(alloc: std.mem.Allocator, path: &[]u8, timeout_secs: u64, client_version: ClientVersion?): !DockerConnectResult;
    fn connectWithPodmanDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithNamedPipe(alloc: std.mem.Allocator, path: &[]u8, timeout_secs: u64, client_version: ClientVersion?): !DockerConnectResult;
    fn connectWithSshDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithSshOptions(alloc: std.mem.Allocator, addr: &[]u8, timeout_secs: u64, client_version: ClientVersion?, options: SshOptions): !DockerConnectResult;
    fn connectWithSocketDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithCustomTransport(alloc: std.mem.Allocator, scheme: &[]u8, addr: &[]u8, timeout_secs: u64, client_version: ClientVersion?): !DockerConnectResult;
    fn connectWithHost(alloc: std.mem.Allocator, host: &[]u8): !DockerConnectResult;
    fn connectWithDefaults(alloc: std.mem.Allocator): !DockerConnectResult;
    fn connectWithContext(alloc: std.mem.Allocator, name: &[]u8): !DockerConnectResult;
    fn connectWithCurrentContext(alloc: std.mem.Allocator): !DockerConnectResult;
    fn setTimeout(_: auto, timeout_secs: u64);
    fn timeoutSecs(): u64;
    fn clientVersion(): ClientVersion;
    fn hasExplicitVersion(): bool;
    fn negotiateVersionFromServer(_: auto, server_api_version: &[]u8): BollardError;
    fn addCustomHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn buildRequest(alloc: std.mem.Allocator, path: &[]u8, method: Method, query_str: (&[]u8)?, body: BodyType, creds: DockerCredentialsHeader, content_type: (&[]u8)?): !BuildRequestResult;
    fn buildGet(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?): !BuildRequestResult;
    fn buildPostJson(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?, json_body: (&[]u8)?): !BuildRequestResult;
    fn buildPostBinary(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?, payload: &[]u8, content_type: &[]u8, creds: DockerCredentialsHeader): !BuildRequestResult;
    fn buildPutBinary(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?, payload: &[]u8, content_type: &[]u8): !BuildRequestResult;
    fn buildDelete(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?): !BuildRequestResult;
    fn buildHead(alloc: std.mem.Allocator, path: &[]u8, query_str: (&[]u8)?): !BuildRequestResult;
    fn processResponseStatus(alloc: std.mem.Allocator, resp: &BollardResponse): !BollardError;
}

export class CustomHeaderPair {
    name: []u8,
    value: []u8,
}

export enum TransportKind {
    Http,
    Https,
    Unix,
    NamedPipe,
    Ssh,
    Mock,
    Custom
}

export class TlsConfig {
    ssl_key: &[]u8,
    ssl_cert: &[]u8,
    ssl_ca: &[]u8,
    fn init(ssl_key: &[]u8, ssl_cert: &[]u8, ssl_ca: &[]u8): TlsConfig;
    fn validateFiles(): BollardError;
}

export class HttpHeader {
    name: []u8,
    value: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum BodyKind {
    Empty,
    Full,
    Stream
}

export class BodyType {
    kind: BodyKind,
    bytes: []u8,
    owned: bool,
    fn empty(): BodyType;
    fn full(alloc: std.mem.Allocator, data: &[]u8): !BodyType;
    fn fullOwned(data: []u8): BodyType;
    fn stream(alloc: std.mem.Allocator, data: &[]u8): !BodyType;
    fn len(): usize;
    fn asSlice(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn bodyFull(alloc: std.mem.Allocator, data: &[]u8): !BodyType;
export fn bodyStream(alloc: std.mem.Allocator, data: &[]u8): !BodyType;
export class BollardRequest {
    method: Method,
    uri: []u8,
    path_and_query: []u8,
    headers: std.ArrayList(HttpHeader),
    body: BodyType,
    fn init(alloc: std.mem.Allocator, method: Method, uri: &[]u8, path_and_query: &[]u8): !BollardRequest;
    fn setHeader(_: auto, alloc: std.mem.Allocator, name: &[]u8, value: &[]u8): !void;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn methodStr(): &[]u8;
    fn toHttp1WireAlloc(alloc: std.mem.Allocator, host_header: &[]u8): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BollardResponse {
    status_code: u16,
    headers: std.ArrayList(HttpHeader),
    body: []u8,
    fn init(alloc: std.mem.Allocator, status_code: u16, body: &[]u8): !BollardResponse;
    fn getHeader(name: &[]u8): (&[]u8)?;
    fn isSuccess(): bool;
    fn isInformational(): bool;
    fn parseHttp1Wire(alloc: std.mem.Allocator, raw: &[]u8): !BollardResponse?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn decodeChunkedBodyAlloc(alloc: std.mem.Allocator, raw: &[]u8): ![]u8;
export class DockerErrorMessage {
    message: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildRequestResult {
    ok: bool,
    request: BollardRequest,
    err: BollardError,
}

export class ConnectResult {
    ok: bool,
    err: BollardError,
}

export class StringPair {
    key: &[]u8,
    value: &[]u8,
}

export class FilterEntry {
    key: &[]u8,
    values: &[]&[]u8,
}

export fn serializeFiltersJsonAlloc(alloc: std.mem.Allocator, filters: &[]FilterEntry): ![]u8;
export fn serializeStringMapJsonAlloc(alloc: std.mem.Allocator, pairs: &[]StringPair): ![]u8;
export fn serializeStringArrayJsonAlloc(alloc: std.mem.Allocator, items: &[]&[]u8): ![]u8;
export enum BollardErrorKind {
    None,
    NoHomePathError,
    CertPathError,
    CertMultipleKeys,
    CertParseError,
    NoNativeCertsError,
    DockerResponseServerError,
    JsonDataError,
    APIVersionParseError,
    RequestTimeoutError,
    DockerStreamError,
    DockerContainerWaitError,
    MissingSessionBuildkitError,
    MissingVersionBuildkitError,
    SessionBuildkitError,
    JsonSerdeError,
    StrParseError,
    IOError,
    StrFmtError,
    HttpClientError,
    HyperResponseError,
    URLEncodedError,
    URLParseError,
    InvalidURIError,
    InvalidRequestPathError,
    InvalidURIPartsError,
    HyperLegacyError,
    UnsupportedURISchemeError,
    SocketNotFoundError,
    DockerContextNotFoundError,
    WebSocketError,
    HttpHeaderNotFoundError,
    HttpHeaderToStrError,
    Base64DecodeError
}

export class BollardError {
    kind: BollardErrorKind,
    message: &[]u8,
    status_code: u16,
    exit_code: i64,
    column: usize,
    count: usize,
    path: &[]u8,
    owned_message: bool,
    owned_path: bool,
    fn ok(): BollardError;
    fn simple(kind: BollardErrorKind, msg: &[]u8): BollardError;
    fn noHomePath(): BollardError;
    fn certPath(path: &[]u8): BollardError;
    fn certMultipleKeys(count: usize, path: &[]u8): BollardError;
    fn certParse(path: &[]u8): BollardError;
    fn dockerResponseServer(status_code: u16, message: &[]u8): BollardError;
    fn jsonData(message: &[]u8, column: usize): BollardError;
    fn apiVersionParse(): BollardError;
    fn requestTimeout(): BollardError;
    fn dockerStream(error_msg: &[]u8): BollardError;
    fn dockerContainerWait(error_msg: &[]u8, code: i64): BollardError;
    fn missingSessionBuildkit(): BollardError;
    fn missingVersionBuildkit(): BollardError;
    fn sessionBuildkit(msg: &[]u8): BollardError;
    fn invalidRequestPath(path: &[]u8): BollardError;
    fn unsupportedUriScheme(uri: &[]u8): BollardError;
    fn socketNotFound(path: &[]u8): BollardError;
    fn dockerContextNotFound(name: &[]u8): BollardError;
    fn httpHeaderNotFound(name: &[]u8): BollardError;
    fn ioError(msg: &[]u8): BollardError;
    fn urlParse(msg: &[]u8): BollardError;
    fn invalidUri(msg: &[]u8): BollardError;
    fn base64Decode(msg: &[]u8): BollardError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isNotFound(): bool;
    fn isConflict(): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CreateExecOptions {
    attach_stdin: bool?,
    attach_stdout: bool?,
    attach_stderr: bool?,
    console_size: [2]usize?,
    detach_keys: (&[]u8)?,
    tty: bool?,
    env: &[]&[]u8,
    cmd: &[]&[]u8,
    privileged: bool?,
    user: (&[]u8)?,
    working_dir: (&[]u8)?,
    fn withCmd(cmd: &[]&[]u8): CreateExecOptions;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CreateExecResults {
    id: &[]u8,
}

export class StartExecOptions {
    detach: bool,
    tty: bool,
    output_capacity: usize?,
    fn defaultOptions(): StartExecOptions;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum StartExecResultKind {
    Attached,
    Detached
}

export class ResizeExecOptions {
    height: u16,
    width: u16,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildCreateExecRequest(alloc: std.mem.Allocator, docker: &Docker, container_name: &[]u8, config: CreateExecOptions): !BuildRequestResult;
export fn buildStartExecRequest(alloc: std.mem.Allocator, docker: &Docker, exec_id: &[]u8, options: StartExecOptions?): !BuildRequestResult;
export fn buildInspectExecRequest(alloc: std.mem.Allocator, docker: &Docker, exec_id: &[]u8): !BuildRequestResult;
export fn buildResizeExecRequest(alloc: std.mem.Allocator, docker: &Docker, exec_id: &[]u8, options: ResizeExecOptions): !BuildRequestResult;
export fn buildListImagesRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListImagesOptions?): !BuildRequestResult;
export fn buildCreateImageRequest(alloc: std.mem.Allocator, docker: &Docker, options: CreateImageOptions?, root_fs: (&[]u8)?, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildInspectImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8): !BuildRequestResult;
export fn buildInspectRegistryImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildPruneImagesRequest(alloc: std.mem.Allocator, docker: &Docker, options: PruneImagesOptions?): !BuildRequestResult;
export fn buildImageHistoryRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8): !BuildRequestResult;
export fn buildSearchImagesRequest(alloc: std.mem.Allocator, docker: &Docker, options: SearchImagesOptions): !BuildRequestResult;
export fn buildRemoveImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8, options: RemoveImageOptions?, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildTagImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8, options: TagImageOptions): !BuildRequestResult;
export fn buildPushImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8, options: PushImageOptions?, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildCommitContainerRequest(alloc: std.mem.Allocator, docker: &Docker, options: CommitContainerOptions, config: ContainerCreateBody): !BuildRequestResult;
export fn buildBuildImageRequest(alloc: std.mem.Allocator, docker: &Docker, options: BuildImageOptions, credentials: &[]RegistryCredentialEntry, tar_context: (&[]u8)?): !BuildRequestResult;
export fn buildPruneBuildRequest(alloc: std.mem.Allocator, docker: &Docker, options: PruneBuildOptions?): !BuildRequestResult;
export fn buildCancelBuildRequest(alloc: std.mem.Allocator, docker: &Docker, build_id: &[]u8): !BuildRequestResult;
export fn buildExportImageRequest(alloc: std.mem.Allocator, docker: &Docker, image_name: &[]u8): !BuildRequestResult;
export fn buildExportImagesRequest(alloc: std.mem.Allocator, docker: &Docker, options: ExportImagesOptions): !BuildRequestResult;
export fn buildImportImageRequest(alloc: std.mem.Allocator, docker: &Docker, options: ImportImageOptions?, tar_payload: &[]u8): !BuildRequestResult;
export class ListImagesOptionsBuilder {
    opts: ListImagesOptions,
    fn init(): ListImagesOptionsBuilder;
    fn all(val: bool): ListImagesOptionsBuilder;
    fn filters(val: &[]FilterEntry): ListImagesOptionsBuilder;
    fn sharedSize(val: bool): ListImagesOptionsBuilder;
    fn digests(val: bool): ListImagesOptionsBuilder;
    fn manifests(val: bool): ListImagesOptionsBuilder;
    fn build(): ListImagesOptions;
}

export class CreateImageOptionsBuilder {
    opts: CreateImageOptions,
    fn init(): CreateImageOptionsBuilder;
    fn fromImage(val: &[]u8): CreateImageOptionsBuilder;
    fn fromSrc(val: &[]u8): CreateImageOptionsBuilder;
    fn repo(val: &[]u8): CreateImageOptionsBuilder;
    fn tag(val: &[]u8): CreateImageOptionsBuilder;
    fn message(val: &[]u8): CreateImageOptionsBuilder;
    fn changes(val: &[]&[]u8): CreateImageOptionsBuilder;
    fn platform(val: &[]u8): CreateImageOptionsBuilder;
    fn build(): CreateImageOptions;
}

export class SearchImagesOptionsBuilder {
    opts: SearchImagesOptions,
    fn init(term: &[]u8): SearchImagesOptionsBuilder;
    fn limit(val: i64): SearchImagesOptionsBuilder;
    fn filters(val: &[]FilterEntry): SearchImagesOptionsBuilder;
    fn build(): SearchImagesOptions;
}

export class RemoveImageOptionsBuilder {
    opts: RemoveImageOptions,
    fn init(): RemoveImageOptionsBuilder;
    fn force(val: bool): RemoveImageOptionsBuilder;
    fn noprune(val: bool): RemoveImageOptionsBuilder;
    fn platforms(val: &[]&[]u8): RemoveImageOptionsBuilder;
    fn build(): RemoveImageOptions;
}

export class TagImageOptionsBuilder {
    opts: TagImageOptions,
    fn init(repo: &[]u8): TagImageOptionsBuilder;
    fn tag(val: &[]u8): TagImageOptionsBuilder;
    fn build(): TagImageOptions;
}

export class PushImageOptionsBuilder {
    opts: PushImageOptions,
    fn init(): PushImageOptionsBuilder;
    fn tag(val: &[]u8): PushImageOptionsBuilder;
    fn platform(val: &[]u8): PushImageOptionsBuilder;
    fn build(): PushImageOptions;
}

export class CommitContainerOptionsBuilder {
    opts: CommitContainerOptions,
    fn init(container: &[]u8): CommitContainerOptionsBuilder;
    fn repo(val: &[]u8): CommitContainerOptionsBuilder;
    fn tag(val: &[]u8): CommitContainerOptionsBuilder;
    fn comment(val: &[]u8): CommitContainerOptionsBuilder;
    fn author(val: &[]u8): CommitContainerOptionsBuilder;
    fn pause(val: bool): CommitContainerOptionsBuilder;
    fn changes(val: &[]u8): CommitContainerOptionsBuilder;
    fn build(): CommitContainerOptions;
}

export class BuildImageOptionsBuilder {
    opts: BuildImageOptions,
    fn init(): BuildImageOptionsBuilder;
    fn dockerfile(val: &[]u8): BuildImageOptionsBuilder;
    fn tag(val: &[]u8): BuildImageOptionsBuilder;
    fn extraHosts(val: &[]u8): BuildImageOptionsBuilder;
    fn remote(val: &[]u8): BuildImageOptionsBuilder;
    fn quiet(val: bool): BuildImageOptionsBuilder;
    fn nocache(val: bool): BuildImageOptionsBuilder;
    fn cachefrom(val: &[]&[]u8): BuildImageOptionsBuilder;
    fn pull(val: bool): BuildImageOptionsBuilder;
    fn rm(val: bool): BuildImageOptionsBuilder;
    fn forcerm(val: bool): BuildImageOptionsBuilder;
    fn memory(val: i64): BuildImageOptionsBuilder;
    fn buildargs(val: &[]StringPair): BuildImageOptionsBuilder;
    fn labels(val: &[]StringPair): BuildImageOptionsBuilder;
    fn networkmode(val: &[]u8): BuildImageOptionsBuilder;
    fn platform(val: &[]u8): BuildImageOptionsBuilder;
    fn target(val: &[]u8): BuildImageOptionsBuilder;
    fn outputs(val: &[]u8): BuildImageOptionsBuilder;
    fn version(val: BuilderVersion): BuildImageOptionsBuilder;
    fn session(val: &[]u8): BuildImageOptionsBuilder;
    fn buildid(val: &[]u8): BuildImageOptionsBuilder;
    fn build(): BuildImageOptions;
}

export class PruneBuildOptionsBuilder {
    opts: PruneBuildOptions,
    fn init(): PruneBuildOptionsBuilder;
    fn keepStorage(bytes: i64): PruneBuildOptionsBuilder;
    fn all(val: bool): PruneBuildOptionsBuilder;
    fn filters(val: &[]FilterEntry): PruneBuildOptionsBuilder;
    fn build(): PruneBuildOptions;
}

export class ImportImageOptionsBuilder {
    opts: ImportImageOptions,
    fn init(): ImportImageOptionsBuilder;
    fn quiet(val: bool): ImportImageOptionsBuilder;
    fn platform(val: &[]&[]u8): ImportImageOptionsBuilder;
    fn build(): ImportImageOptions;
}

export enum BuilderVersion {
    BuilderV1 = 1,
    BuilderBuildKit = 2
}

export class ListImagesOptions {
    all: bool,
    filters: &[]FilterEntry,
    shared_size: bool,
    digests: bool,
    manifests: bool,
    fn defaultOptions(): ListImagesOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CreateImageOptions {
    from_image: (&[]u8)?,
    from_src: (&[]u8)?,
    repo: (&[]u8)?,
    tag: (&[]u8)?,
    message: (&[]u8)?,
    changes: &[]&[]u8,
    platform: (&[]u8)?,
    fn fromImage(image: &[]u8, tag: (&[]u8)?): CreateImageOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PruneImagesOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SearchImagesOptions {
    term: &[]u8,
    limit: i64?,
    filters: &[]FilterEntry,
    fn init(term: &[]u8): SearchImagesOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RemoveImageOptions {
    force: bool,
    noprune: bool,
    platforms: &[]&[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TagImageOptions {
    repo: &[]u8,
    tag: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PushImageOptions {
    tag: (&[]u8)?,
    platform: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CommitContainerOptions {
    container: &[]u8,
    repo: (&[]u8)?,
    tag: (&[]u8)?,
    comment: (&[]u8)?,
    author: (&[]u8)?,
    pause: bool,
    changes: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class BuildImageOptions {
    dockerfile: &[]u8,
    t: (&[]u8)?,
    extra_hosts: (&[]u8)?,
    remote: (&[]u8)?,
    q: bool,
    nocache: bool,
    cachefrom: &[]&[]u8,
    pull: bool,
    rm: bool,
    forcerm: bool,
    memory: i64?,
    memswap: i64?,
    cpushares: i64?,
    cpusetcpus: (&[]u8)?,
    cpuperiod: i64?,
    cpuquota: i64?,
    buildargs: &[]StringPair,
    shmsize: i64?,
    squash: bool,
    labels: &[]StringPair,
    networkmode: (&[]u8)?,
    platform: (&[]u8)?,
    target: (&[]u8)?,
    outputs: (&[]u8)?,
    version: BuilderVersion,
    session: (&[]u8)?,
    buildid: (&[]u8)?,
    fn defaultOptions(): BuildImageOptions;
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PruneBuildOptions {
    keep_storage: i64?,
    all: bool,
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ExportImagesOptions {
    names: &[]&[]u8,
    platform: &[]&[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ImportImageOptions {
    quiet: bool,
    platform: &[]&[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn extractJsonIntField(json_text: &[]u8, field_name: &[]u8): i64?;
export fn extractJsonBoolField(json_text: &[]u8, field_name: &[]u8): bool?;
export class ContainerCreateResponse {
    id: []u8,
    warnings: std.ArrayList([]u8),
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerCreateResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum ContainerStateStatus {
    Empty,
    Created,
    Running,
    Paused,
    Restarting,
    Removing,
    Exited,
    Dead
}

export class ContainerState {
    status: ContainerStateStatus,
    running: bool,
    paused: bool,
    restarting: bool,
    oom_killed: bool,
    dead: bool,
    pid: i64,
    exit_code: i64,
    error_msg: ([]u8)?,
    started_at: ([]u8)?,
    finished_at: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerState;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerInspectResponse {
    id: ([]u8)?,
    created: ([]u8)?,
    path: ([]u8)?,
    image: ([]u8)?,
    name: ([]u8)?,
    restart_count: i64,
    driver: ([]u8)?,
    platform: ([]u8)?,
    state: ContainerState,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerInspectResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ContainerWaitResponse {
    status_code: i64,
    error_message: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ContainerWaitResponse;
    fn isZeroExit(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum FilesystemChangeKind {
    Modified = 0,
    Added = 1,
    Deleted = 2
}

export class FilesystemChange {
    path: &[]u8,
    kind: FilesystemChangeKind,
}

export class SystemVersion {
    version: ([]u8)?,
    api_version: ([]u8)?,
    min_api_version: ([]u8)?,
    git_commit: ([]u8)?,
    go_version: ([]u8)?,
    os: ([]u8)?,
    arch: ([]u8)?,
    kernel_version: ([]u8)?,
    experimental: bool,
    build_time: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !SystemVersion;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SystemInfo {
    id: ([]u8)?,
    containers: i64,
    containers_running: i64,
    containers_paused: i64,
    containers_stopped: i64,
    images: i64,
    driver: ([]u8)?,
    mem_total: i64,
    ncpu: i64,
    operating_system: ([]u8)?,
    os_type: ([]u8)?,
    architecture: ([]u8)?,
    server_version: ([]u8)?,
    name: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !SystemInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildInfo {
    id: ([]u8)?,
    stream: ([]u8)?,
    error_msg: ([]u8)?,
    status: ([]u8)?,
    progress: ([]u8)?,
    aux_id: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !BuildInfo;
    fn hasError(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CreateImageInfo {
    id: ([]u8)?,
    status: ([]u8)?,
    progress: ([]u8)?,
    error_msg: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !CreateImageInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PushImageInfo {
    id: ([]u8)?,
    status: ([]u8)?,
    progress: ([]u8)?,
    error_msg: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !PushImageInfo;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ExecInspectResponse {
    can_remove: bool,
    detach_keys: ([]u8)?,
    id: ([]u8)?,
    running: bool,
    exit_code: i64?,
    open_stdin: bool,
    open_stderr: bool,
    open_stdout: bool,
    container_id: ([]u8)?,
    pid: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ExecInspectResponse;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ImageInspect {
    id: ([]u8)?,
    parent: ([]u8)?,
    comment: ([]u8)?,
    created: ([]u8)?,
    docker_version: ([]u8)?,
    author: ([]u8)?,
    architecture: ([]u8)?,
    os: ([]u8)?,
    size: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ImageInspect;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class EventMessage {
    event_type: ([]u8)?,
    action: ([]u8)?,
    status: ([]u8)?,
    id: ([]u8)?,
    from: ([]u8)?,
    scope: ([]u8)?,
    time: i64,
    time_nano: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !EventMessage;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NetworkModel {
    name: ([]u8)?,
    id: ([]u8)?,
    created: ([]u8)?,
    scope: ([]u8)?,
    driver: ([]u8)?,
    enable_ipv6: bool,
    internal: bool,
    attachable: bool,
    ingress: bool,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !NetworkModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class VolumeModel {
    name: ([]u8)?,
    driver: ([]u8)?,
    mountpoint: ([]u8)?,
    created_at: ([]u8)?,
    scope: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !VolumeModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class TarArchiveBuilder {
    buf: std.ArrayList(u8),
    file_count: usize,
    fn init(): TarArchiveBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addFile(_: auto, alloc: std.mem.Allocator, rel_path: &[]u8, content: &[]u8, mode: u32): !void;
    fn finishAlloc(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class IpamConfig {
    subnet: (&[]u8)?,
    ip_range: (&[]u8)?,
    gateway: (&[]u8)?,
}

export class Ipam {
    driver: (&[]u8)?,
    config: &[]IpamConfig,
    options: &[]StringPair,
}

export class NetworkCreateRequest {
    name: &[]u8,
    driver: (&[]u8)?,
    internal: bool?,
    attachable: bool?,
    ingress: bool?,
    enable_ipv6: bool?,
    ipam: Ipam?,
    options: &[]StringPair,
    labels: &[]StringPair,
    fn init(name: &[]u8): NetworkCreateRequest;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class InspectNetworkOptions {
    verbose: bool,
    scope: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListNetworksOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class NetworkConnectRequest {
    container: &[]u8,
    ipv4_address: (&[]u8)?,
    ipv6_address: (&[]u8)?,
    aliases: &[]&[]u8,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class NetworkDisconnectRequest {
    container: &[]u8,
    force: bool,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PruneNetworksOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildCreateNetworkRequest(alloc: std.mem.Allocator, docker: &Docker, config: NetworkCreateRequest): !BuildRequestResult;
export fn buildRemoveNetworkRequest(alloc: std.mem.Allocator, docker: &Docker, network_name: &[]u8): !BuildRequestResult;
export fn buildInspectNetworkRequest(alloc: std.mem.Allocator, docker: &Docker, network_name: &[]u8, options: InspectNetworkOptions?): !BuildRequestResult;
export fn buildListNetworksRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListNetworksOptions?): !BuildRequestResult;
export fn buildConnectNetworkRequest(alloc: std.mem.Allocator, docker: &Docker, network_name: &[]u8, config: NetworkConnectRequest): !BuildRequestResult;
export fn buildDisconnectNetworkRequest(alloc: std.mem.Allocator, docker: &Docker, network_name: &[]u8, config: NetworkDisconnectRequest): !BuildRequestResult;
export fn buildPruneNetworksRequest(alloc: std.mem.Allocator, docker: &Docker, options: PruneNetworksOptions?): !BuildRequestResult;
export enum NodeRole {
    Worker,
    Manager
}

export enum NodeAvailability {
    Active,
    Pause,
    Drain
}

export class NodeSpec {
    name: (&[]u8)?,
    labels: &[]StringPair,
    role: NodeRole?,
    availability: NodeAvailability?,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListNodesOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DeleteNodeOptions {
    force: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpdateNodeOptions {
    version: i64,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListNodesRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListNodesOptions?): !BuildRequestResult;
export fn buildInspectNodeRequest(alloc: std.mem.Allocator, docker: &Docker, node_name: &[]u8): !BuildRequestResult;
export fn buildDeleteNodeRequest(alloc: std.mem.Allocator, docker: &Docker, node_name: &[]u8, options: DeleteNodeOptions?): !BuildRequestResult;
export fn buildUpdateNodeRequest(alloc: std.mem.Allocator, docker: &Docker, node_name: &[]u8, spec: NodeSpec, options: UpdateNodeOptions): !BuildRequestResult;
export class PluginPrivilege {
    name: &[]u8,
    description: &[]u8,
    value: &[]&[]u8,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn serializePrivilegesJsonAlloc(alloc: std.mem.Allocator, privileges: &[]PluginPrivilege): ![]u8;
export class ListPluginsOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RemovePluginOptions {
    force: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class EnablePluginOptions {
    timeout: i64,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DisablePluginOptions {
    force: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class GetPluginPrivilegesOptions {
    remote: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class InstallPluginOptions {
    remote: &[]u8,
    name: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CreatePluginOptions {
    name: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpgradePluginOptions {
    remote: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListPluginsRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListPluginsOptions?): !BuildRequestResult;
export fn buildInspectPluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8): !BuildRequestResult;
export fn buildRemovePluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, options: RemovePluginOptions?): !BuildRequestResult;
export fn buildEnablePluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, options: EnablePluginOptions?): !BuildRequestResult;
export fn buildDisablePluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, options: DisablePluginOptions?): !BuildRequestResult;
export fn buildGetPluginPrivilegesRequest(alloc: std.mem.Allocator, docker: &Docker, options: GetPluginPrivilegesOptions): !BuildRequestResult;
export fn buildInstallPluginRequest(alloc: std.mem.Allocator, docker: &Docker, options: InstallPluginOptions, privileges: &[]PluginPrivilege, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildCreatePluginRequest(alloc: std.mem.Allocator, docker: &Docker, options: CreatePluginOptions, tar_payload: &[]u8): !BuildRequestResult;
export fn buildUpgradePluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, options: UpgradePluginOptions, privileges: &[]PluginPrivilege, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildPushPluginRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildSetPluginConfigRequest(alloc: std.mem.Allocator, docker: &Docker, plugin_name: &[]u8, settings: &[]&[]u8): !BuildRequestResult;
export enum LogOutputKind {
    StdIn = 0,
    StdOut = 1,
    StdErr = 2,
    Console = 3
}

export class LogOutput {
    kind: LogOutputKind,
    message: []u8,
    fn stdIn(alloc: std.mem.Allocator, data: &[]u8): !LogOutput;
    fn stdOut(alloc: std.mem.Allocator, data: &[]u8): !LogOutput;
    fn stdErr(alloc: std.mem.Allocator, data: &[]u8): !LogOutput;
    fn console(alloc: std.mem.Allocator, data: &[]u8): !LogOutput;
    fn asBytes(): &[]u8;
    fn isStdOut(): bool;
    fn isStdErr(): bool;
    fn isStdIn(): bool;
    fn isConsole(): bool;
    fn streamName(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn encodeMultiplexedFrameAlloc(alloc: std.mem.Allocator, stream_type: LogOutputKind, payload: &[]u8): ![]u8;
export enum StreamFraming {
    Raw,
    Multiplexed
}

export enum LogDecoderStateKind {
    WaitingHeader,
    WaitingPayload
}

export class LogDecodeResult {
    has_item: bool,
    item: LogOutput,
    err: BollardError,
    fn needMore(): LogDecodeResult;
    fn some(item: LogOutput): LogDecodeResult;
    fn fail(err: BollardError): LogDecodeResult;
}

export class NewlineLogOutputDecoder {
    state: LogDecoderStateKind,
    pending_stream_type: u8,
    pending_payload_len: usize,
    framing: StreamFraming,
    is_tcp: bool,
    fn init(framing: StreamFraming, is_tcp: bool): NewlineLogOutputDecoder;
    fn decode(_: auto, alloc: std.mem.Allocator, src: &mut std.ArrayList(u8)): !LogDecodeResult;
    fn decodeEof(_: auto, alloc: std.mem.Allocator, src: &mut std.ArrayList(u8)): !LogDecodeResult;
    fn decodeAll(alloc: std.mem.Allocator, data: &[]u8, framing: StreamFraming, is_tcp: bool): !std.ArrayList(LogOutput);
}

export class JsonLineDecodeResult {
    has_item: bool,
    json_slice: []u8,
    err: BollardError,
    fn needMore(): JsonLineDecodeResult;
    fn some(slice: []u8): JsonLineDecodeResult;
    fn fail(err: BollardError): JsonLineDecodeResult;
}

export class JsonLineDecoder {
    total_decoded: usize,
    fn init(): JsonLineDecoder;
    fn decode(_: auto, alloc: std.mem.Allocator, src: &mut std.ArrayList(u8)): !JsonLineDecodeResult;
    fn decodeEof(_: auto, alloc: std.mem.Allocator, src: &mut std.ArrayList(u8)): !JsonLineDecodeResult;
    fn decodeInternal(_: auto, alloc: std.mem.Allocator, src: &mut std.ArrayList(u8), eof: bool): !JsonLineDecodeResult;
}

export class StreamReader {
    data: &[]u8,
    offset: usize,
    fn init(data: &[]u8): StreamReader;
    fn remaining(): usize;
    fn isEof(): bool;
    fn read(_: auto, dest: []u8): usize;
    fn readAllAlloc(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class AsyncUpgraded {
    read_buf: std.ArrayList(u8),
    write_buf: std.ArrayList(u8),
    closed: bool,
    fn init(): AsyncUpgraded;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn feedIncoming(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn writeInput(_: auto, alloc: std.mem.Allocator, data: &[]u8): !usize;
    fn shutdown(_: auto);
}

export fn consumeFront(buf: &mut std.ArrayList(u8), count: usize);
export fn freeLogOutputList(alloc: std.mem.Allocator, list: &mut std.ArrayList(LogOutput));
export class SecretSpec {
    name: (&[]u8)?,
    labels: &[]StringPair,
    data: (&[]u8)?,
    driver: DriverSpec?,
    templating: DriverSpec?,
    fn init(name: &[]u8, data_b64: &[]u8): SecretSpec;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListSecretsOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpdateSecretOptions {
    version: i64,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListSecretsRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListSecretsOptions?): !BuildRequestResult;
export fn buildCreateSecretRequest(alloc: std.mem.Allocator, docker: &Docker, spec: SecretSpec): !BuildRequestResult;
export fn buildCreateSecretFromBytesRequest(alloc: std.mem.Allocator, docker: &Docker, name: &[]u8, raw_data: &[]u8, labels: &[]StringPair): !BuildRequestResult;
export fn buildInspectSecretRequest(alloc: std.mem.Allocator, docker: &Docker, secret_id: &[]u8): !BuildRequestResult;
export fn buildDeleteSecretRequest(alloc: std.mem.Allocator, docker: &Docker, secret_id: &[]u8): !BuildRequestResult;
export fn buildUpdateSecretRequest(alloc: std.mem.Allocator, docker: &Docker, secret_id: &[]u8, spec: SecretSpec, options: UpdateSecretOptions): !BuildRequestResult;
export class ServiceContainerSpec {
    image: &[]u8,
    args: &[]&[]u8,
    env: &[]&[]u8,
    labels: &[]StringPair,
}

export class ServiceSpec {
    name: (&[]u8)?,
    labels: &[]StringPair,
    container_spec: ServiceContainerSpec?,
    replicas: u64?,
    fn init(name: &[]u8, image: &[]u8): ServiceSpec;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ListServicesOptions {
    filters: &[]FilterEntry,
    status: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class InspectServiceOptions {
    insert_defaults: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpdateServiceOptions {
    version: i64,
    registry_auth_from: &[]u8,
    rollback: (&[]u8)?,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class ServiceLogsOptions {
    details: bool,
    follow: bool,
    stdout: bool,
    stderr: bool,
    since: i64,
    timestamps: bool,
    tail: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListServicesRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListServicesOptions?): !BuildRequestResult;
export fn buildCreateServiceRequest(alloc: std.mem.Allocator, docker: &Docker, service_spec: ServiceSpec, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildInspectServiceRequest(alloc: std.mem.Allocator, docker: &Docker, service_name: &[]u8, options: InspectServiceOptions?): !BuildRequestResult;
export fn buildDeleteServiceRequest(alloc: std.mem.Allocator, docker: &Docker, service_name: &[]u8): !BuildRequestResult;
export fn buildUpdateServiceRequest(alloc: std.mem.Allocator, docker: &Docker, service_name: &[]u8, spec: ServiceSpec, options: UpdateServiceOptions, credentials: DockerCredentials?): !BuildRequestResult;
export fn buildServiceLogsRequest(alloc: std.mem.Allocator, docker: &Docker, service_name: &[]u8, options: ServiceLogsOptions?): !BuildRequestResult;
export enum KnownHostsPolicy {
    Strict,
    Add,
    Accept
}

export class SshOptions {
    keypair_path: (&[]u8)?,
    user_known_hosts_file: (&[]u8)?,
    config_file: (&[]u8)?,
    connect_timeout_secs: u64?,
    known_hosts_check: KnownHostsPolicy,
    max_channels_per_master: usize,
    max_masters_per_client: usize,
    channel_acquire_timeout_secs: u64,
    fn new(): SshOptions;
    fn withKeypairPath(path: &[]u8): SshOptions;
    fn withUserKnownHostsFile(path: &[]u8): SshOptions;
    fn withConfigFile(path: &[]u8): SshOptions;
    fn withConnectTimeoutSecs(secs: u64): SshOptions;
    fn withKnownHostsCheck(policy: KnownHostsPolicy): SshOptions;
    fn withMaxChannelsPerMaster(limit: usize): SshOptions;
    fn withMaxMastersPerClient(limit: usize): SshOptions;
    fn withChannelAcquireTimeoutSecs(secs: u64): SshOptions;
    fn effectiveConnectTimeoutSecs(): u64;
}

export class SshAuthority {
    user: (&[]u8)?,
    host: &[]u8,
    port: u16?,
    remote_path: (&[]u8)?,
    fn parse(raw: &[]u8): SshAuthority?;
    fn destinationAlloc(alloc: std.mem.Allocator): ![]u8;
    fn toUriAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildSshDialStdioArgsAlloc(alloc: std.mem.Allocator, authority: SshAuthority, options: SshOptions, control_path: (&[]u8)?): !std.ArrayList([]u8);
export class SshMasterEntry {
    id: u64,
    control_path: []u8,
    active_channels: usize,
    max_channels: usize,
    retired: bool,
    fn hasCapacity(): bool;
    fn isIdle(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SshChannelLease {
    master_id: u64,
    active: bool,
}

export class SshPool {
    masters: std.ArrayList(SshMasterEntry),
    next_master_id: u64,
    max_channels_per_master: usize,
    max_masters_per_client: usize,
    fn init(max_channels: usize, max_masters: usize): SshPool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn liveMasterCount(): usize;
    fn acquire(_: auto, alloc: std.mem.Allocator): !SshChannelLease?;
    fn releaseLease(_: auto, alloc: std.mem.Allocator, lease: &mut SshChannelLease);
    fn retireMaster(_: auto, alloc: std.mem.Allocator, master_id: u64);
}

export class SshConnector {
    options: SshOptions,
    authority: &[]u8,
    pool: SshPool,
    fn init(options: SshOptions, authority: &[]u8): SshConnector;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn parsedAuthority(): SshAuthority?;
}

export fn extractSshStderrLineAlloc(alloc: std.mem.Allocator, buf: &mut std.ArrayList(u8)): !([]u8)?;
export fn freeArgv(alloc: std.mem.Allocator, argv: &mut std.ArrayList([]u8));
export class SwarmInitRequest {
    listen_addr: &[]u8,
    advertise_addr: (&[]u8)?,
    data_path_addr: (&[]u8)?,
    data_path_port: u32?,
    force_new_cluster: bool,
    subnet_size: u32?,
    default_addr_pool: &[]&[]u8,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SwarmJoinRequest {
    listen_addr: &[]u8,
    advertise_addr: (&[]u8)?,
    data_path_addr: (&[]u8)?,
    remote_addrs: &[]&[]u8,
    join_token: &[]u8,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class SwarmSpec {
    name: (&[]u8)?,
    labels: &[]StringPair,
    autolock_managers: bool?,
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LeaveSwarmOptions {
    force: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class UpdateSwarmOptions {
    version: i64,
    rotate_worker_token: bool,
    rotate_manager_token: bool,
    rotate_manager_unlock_key: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildInitSwarmRequest(alloc: std.mem.Allocator, docker: &Docker, config: SwarmInitRequest): !BuildRequestResult;
export fn buildInspectSwarmRequest(alloc: std.mem.Allocator, docker: &Docker): !BuildRequestResult;
export fn buildJoinSwarmRequest(alloc: std.mem.Allocator, docker: &Docker, config: SwarmJoinRequest): !BuildRequestResult;
export fn buildLeaveSwarmRequest(alloc: std.mem.Allocator, docker: &Docker, options: LeaveSwarmOptions?): !BuildRequestResult;
export fn buildUpdateSwarmRequest(alloc: std.mem.Allocator, docker: &Docker, spec: SwarmSpec, options: UpdateSwarmOptions): !BuildRequestResult;
export class SwarmJoinTokens {
    worker: ([]u8)?,
    manager: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !SwarmJoinTokens;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SwarmModel {
    id: ([]u8)?,
    version_index: i64,
    created_at: ([]u8)?,
    updated_at: ([]u8)?,
    join_tokens: SwarmJoinTokens,
    root_rotation_in_progress: bool,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !SwarmModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ServiceModel {
    id: ([]u8)?,
    version_index: i64,
    created_at: ([]u8)?,
    updated_at: ([]u8)?,
    name: ([]u8)?,
    image: ([]u8)?,
    replicas: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ServiceModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class NodeModel {
    id: ([]u8)?,
    version_index: i64,
    created_at: ([]u8)?,
    updated_at: ([]u8)?,
    hostname: ([]u8)?,
    role: ([]u8)?,
    availability: ([]u8)?,
    status_state: ([]u8)?,
    addr: ([]u8)?,
    is_leader: bool,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !NodeModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum TaskState {
    New,
    Allocated,
    Pending,
    Assigned,
    Accepted,
    Preparing,
    Ready,
    Starting,
    Running,
    Complete,
    Shutdown,
    Failed,
    Rejected,
    Remove,
    Orphaned,
    Unknown
}

export class TaskModel {
    id: ([]u8)?,
    version_index: i64,
    service_id: ([]u8)?,
    node_id: ([]u8)?,
    slot: i64,
    state: TaskState,
    desired_state: TaskState,
    container_id: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !TaskModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SecretModel {
    id: ([]u8)?,
    version_index: i64,
    created_at: ([]u8)?,
    updated_at: ([]u8)?,
    name: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !SecretModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PluginModel {
    id: ([]u8)?,
    name: ([]u8)?,
    enabled: bool,
    plugin_reference: ([]u8)?,
    description: ([]u8)?,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !PluginModel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SpaceReclaimedResponse {
    space_reclaimed: i64,
    fn parseJson(json_text: &[]u8): SpaceReclaimedResponse;
}

export class ImageSearchResponseItem {
    name: ([]u8)?,
    description: ([]u8)?,
    is_official: bool,
    is_automated: bool,
    star_count: i64,
    fn parseJson(alloc: std.mem.Allocator, json_text: &[]u8): !ImageSearchResponseItem;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SwarmStatus {
    node_state: &[]u8,
    is_control_available: bool,
    fn parse(raw: &[]u8): SwarmStatus;
    fn isActive(): bool;
}

export class PingInfo {
    api_version: (&[]u8)?,
    os_type: (&[]u8)?,
    experimental: bool,
    builder_version: BuilderVersion?,
    swarm: SwarmStatus?,
    fn fromResponse(resp: &BollardResponse): PingInfo;
}

export class EventsOptions {
    since: (&[]u8)?,
    until: (&[]u8)?,
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class DataUsageOptions {
    types: &[]&[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildVersionRequest(alloc: std.mem.Allocator, docker: &Docker): !BuildRequestResult;
export fn buildInfoRequest(alloc: std.mem.Allocator, docker: &Docker): !BuildRequestResult;
export fn buildPingRequest(alloc: std.mem.Allocator, docker: &Docker): !BuildRequestResult;
export fn buildPingHeadRequest(alloc: std.mem.Allocator, docker: &Docker): !BuildRequestResult;
export fn buildEventsRequest(alloc: std.mem.Allocator, docker: &Docker, options: EventsOptions?): !BuildRequestResult;
export fn buildDfRequest(alloc: std.mem.Allocator, docker: &Docker, options: DataUsageOptions?): !BuildRequestResult;
export class ListTasksOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class TaskLogsOptions {
    details: bool,
    follow: bool,
    stdout: bool,
    stderr: bool,
    since: i64,
    timestamps: bool,
    tail: &[]u8,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListTasksRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListTasksOptions?): !BuildRequestResult;
export fn buildInspectTaskRequest(alloc: std.mem.Allocator, docker: &Docker, task_id: &[]u8): !BuildRequestResult;
export fn buildTaskLogsRequest(alloc: std.mem.Allocator, docker: &Docker, task_id: &[]u8, options: TaskLogsOptions?): !BuildRequestResult;
export class ExecuteResult {
    ok: bool,
    response: BollardResponse,
    err: BollardError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MockRoute {
    method: &[]u8,
    path_prefix: &[]u8,
    status_code: u16,
    content_type: &[]u8,
    body: &[]u8,
}

export class MockTransport {
    routes: std.ArrayList(MockRoute),
    recorded_paths: std.ArrayList([]u8),
    fn init(): MockTransport;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addRoute(_: auto, alloc: std.mem.Allocator, route: MockRoute): !void;
    fn execute(_: auto, alloc: std.mem.Allocator, req: &BollardRequest): !ExecuteResult;
    fn requestCount(): usize;
}

export class HostPort {
    host: &[]u8,
    port: u16,
}

export fn splitHostPort(addr: &[]u8, default_port: u16): HostPort;
export fn decodeJsonStreamAlloc(alloc: std.mem.Allocator, body: &[]u8): !std.ArrayList([]u8);
export fn decodeLogStreamAlloc(alloc: std.mem.Allocator, body: &[]u8, tty: bool): !std.ArrayList(LogOutput);
export fn decodePathStatHeaderAlloc(alloc: std.mem.Allocator, b64_header: &[]u8): !OwnedPathStat?;
export class OwnedPathStat {
    name: []u8,
    size: u64,
    mode: u32,
    mtime: []u8,
    link_target: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export fn freeStringList(alloc: std.mem.Allocator, list: &mut std.ArrayList([]u8));
export enum ClientTypeKind {
    Unix,
    Http,
    SSL,
    NamedPipe,
    Ssh,
    Custom
}

export class ClientType {
    kind: ClientTypeKind,
    custom_scheme: &[]u8,
    fn unix(): ClientType;
    fn http(): ClientType;
    fn ssl(): ClientType;
    fn namedPipe(): ClientType;
    fn ssh(): ClientType;
    fn custom(custom_scheme_str: &[]u8): ClientType;
    fn scheme(): &[]u8;
}

export class ClientVersion {
    major_version: usize,
    minor_version: usize,
    fn init(major: usize, minor: usize): ClientVersion;
    fn parse(s: &[]u8): ClientVersion?;
    fn eql(other: ClientVersion): bool;
    fn isLessThan(other: ClientVersion): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn isPathSegmentUnescaped(b: u8): bool;
export fn isReferenceUnescaped(b: u8): bool;
export fn isQueryUnescaped(b: u8): bool;
export fn escapeSegmentAlloc(alloc: std.mem.Allocator, value: &[]u8): ![]u8;
export fn escapeReferenceAlloc(alloc: std.mem.Allocator, value: &[]u8): ![]u8;
export fn encodeQueryComponentAlloc(alloc: std.mem.Allocator, value: &[]u8): ![]u8;
export fn percentDecodeAlloc(alloc: std.mem.Allocator, input: &[]u8): ![]u8;
export fn checkDotSegments(alloc: std.mem.Allocator, path: &[]u8): !BollardError;
export class QueryParam {
    key: &[]u8,
    value: &[]u8,
}

export class QueryBuilder {
    buf: std.ArrayList(u8),
    count: usize,
    fn init(): QueryBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn add(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn addBool(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: bool): !void;
    fn addInt(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: i64): !void;
    fn addUsize(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: usize): !void;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class UriParseResult {
    ok: bool,
    uri: Uri,
    err: BollardError,
}

export class Uri {
    encoded: []u8,
    path_start: usize,
    query_start: usize?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn asStr(): &[]u8;
    fn path(): &[]u8;
    fn pathAndQuery(): &[]u8;
    fn query(): (&[]u8)?;
    fn socketHostAlloc(alloc: std.mem.Allocator, socket: &[]u8, client_type: ClientType): ![]u8;
    fn parse(alloc: std.mem.Allocator, socket: &[]u8, client_type: ClientType, req_path: &[]u8, query_str: (&[]u8)?, client_version: ClientVersion?): !UriParseResult;
}

export class ListVolumesOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class VolumeCreateRequest {
    name: (&[]u8)?,
    driver: (&[]u8)?,
    driver_opts: &[]StringPair,
    labels: &[]StringPair,
    fn init(name: &[]u8): VolumeCreateRequest;
    fn toJsonAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class RemoveVolumeOptions {
    force: bool,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class PruneVolumesOptions {
    filters: &[]FilterEntry,
    fn toQueryAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn buildListVolumesRequest(alloc: std.mem.Allocator, docker: &Docker, options: ListVolumesOptions?): !BuildRequestResult;
export fn buildCreateVolumeRequest(alloc: std.mem.Allocator, docker: &Docker, config: VolumeCreateRequest): !BuildRequestResult;
export fn buildInspectVolumeRequest(alloc: std.mem.Allocator, docker: &Docker, volume_name: &[]u8): !BuildRequestResult;
export fn buildRemoveVolumeRequest(alloc: std.mem.Allocator, docker: &Docker, volume_name: &[]u8, options: RemoveVolumeOptions?): !BuildRequestResult;
export fn buildPruneVolumesRequest(alloc: std.mem.Allocator, docker: &Docker, options: PruneVolumesOptions?): !BuildRequestResult;
export enum SecretSourceKind {
    File,
    Env,
    Bytes
}

export class SecretSource {
    kind: SecretSourceKind,
    path_or_env: &[]u8,
    data: &[]u8,
    fn file(path: &[]u8): SecretSource;
    fn env(var_name: &[]u8): SecretSource;
    fn bytes(data: &[]u8): SecretSource;
}

export class NamedSecret {
    id: &[]u8,
    source: SecretSource,
}

export enum SshAgentSourceKind {
    Default,
    SocketPath,
    KeyFile
}

export class SshAgentSource {
    kind: SshAgentSourceKind,
    path: &[]u8,
    fn defaultAgent(): SshAgentSource;
    fn socketPath(path: &[]u8): SshAgentSource;
    fn keyFile(path: &[]u8): SshAgentSource;
}

export class NamedSshAgent {
    id: &[]u8,
    source: SshAgentSource,
}

export class ImageBuildSessionProviders {
    secrets: std.ArrayList(NamedSecret),
    ssh_agents: std.ArrayList(NamedSshAgent),
    ssh_enabled: bool,
    fn init(): ImageBuildSessionProviders;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setSecret(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: SecretSource): !void;
    fn setSshAgent(_: auto, alloc: std.mem.Allocator, id: (&[]u8)?, value: SshAgentSource): !void;
    fn enableSsh(_: auto, enabled: bool);
    fn hasProviders(): bool;
}

export class ImageBuildHostIp {
    host: &[]u8,
    ip: &[]u8,
    fn init(host: &[]u8, ip: &[]u8): ImageBuildHostIp;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum ImageBuildNetworkMode {
    Default,
    Host,
    None
}

export class ImageBuildPlatform {
    os: &[]u8,
    architecture: &[]u8,
    variant: (&[]u8)?,
    fn init(os: &[]u8, arch: &[]u8, variant: (&[]u8)?): ImageBuildPlatform;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
}

export enum ImageBuildOutputCompression {
    Uncompressed,
    Gzip,
    EStargz,
    Zstd
}

export enum NamedContextKind {
    LocalDir,
    DockerImage,
    OciLayout,
    Url
}

export class NamedContext {
    name: &[]u8,
    kind: NamedContextKind,
    location: &[]u8,
    fn localDir(name: &[]u8, path: &[]u8): NamedContext;
    fn dockerImage(name: &[]u8, image_ref: &[]u8): NamedContext;
    fn ociLayout(name: &[]u8, path: &[]u8): NamedContext;
    fn url(name: &[]u8, target_url: &[]u8): NamedContext;
    fn frontendValueAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class CacheOptionsEntry {
    cache_type: &[]u8,
    attrs: &[]StringPair,
    fn registry(ref_name: &[]u8): CacheOptionsEntry;
    fn inlineCache(): CacheOptionsEntry;
    fn init(cache_type: &[]u8, attrs: &[]StringPair): CacheOptionsEntry;
}

export enum ImageBuildLoadInputKind {
    LocalDir,
    TarBuffer,
    RemoteUrl
}

export class ImageBuildLoadInput {
    kind: ImageBuildLoadInputKind,
    path_or_url: &[]u8,
    tar_bytes: &[]u8,
    fn fromPath(path: &[]u8): ImageBuildLoadInput;
    fn fromTar(tar_bytes: &[]u8): ImageBuildLoadInput;
    fn fromUrl(url: &[]u8): ImageBuildLoadInput;
}

export class ImageBuildFrontendOptions {
    dockerfile: &[]u8,
    pull: bool,
    target: (&[]u8)?,
    nocache: bool,
    shmsize: u64?,
    force_network_mode: ImageBuildNetworkMode?,
    build_args: std.ArrayList(StringPair),
    labels: std.ArrayList(StringPair),
    platforms: std.ArrayList(ImageBuildPlatform),
    extra_hosts: std.ArrayList(ImageBuildHostIp),
    cache_to: std.ArrayList(CacheOptionsEntry),
    cache_from: std.ArrayList(CacheOptionsEntry),
    named_contexts: std.ArrayList(NamedContext),
    providers: ImageBuildSessionProviders,
    fn init(): ImageBuildFrontendOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setDockerfile(_: auto, path: &[]u8);
    fn setPull(_: auto, pull: bool);
    fn setTarget(_: auto, target: &[]u8);
    fn setNoCache(_: auto, nocache: bool);
    fn setShmSize(_: auto, bytes: u64);
    fn setForceNetworkMode(_: auto, mode: ImageBuildNetworkMode);
    fn addBuildArg(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn addLabel(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn addPlatform(_: auto, alloc: std.mem.Allocator, platform: ImageBuildPlatform): !void;
    fn addExtraHost(_: auto, alloc: std.mem.Allocator, host_ip: ImageBuildHostIp): !void;
    fn addCacheTo(_: auto, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void;
    fn addCacheFrom(_: auto, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void;
    fn addNamedContext(_: auto, alloc: std.mem.Allocator, ctx: NamedContext): !void;
    fn toFrontendAttrsAlloc(alloc: std.mem.Allocator): !std.ArrayList(OwnedAttrPair);
}

export class OwnedAttrPair {
    key: []u8,
    value: []u8,
}

export fn pushAttr(alloc: std.mem.Allocator, list: &mut std.ArrayList(OwnedAttrPair), key: &[]u8, value: &[]u8): !void;
export fn freeOwnedAttrs(alloc: std.mem.Allocator, list: &mut std.ArrayList(OwnedAttrPair));
export enum ChannelEndpointKind {
    Tcp,
    UnixSocket,
    DockerGrpcHijack,
    ContainerDialStdio
}

export class BuildkitChannel {
    endpoint_kind: ChannelEndpointKind,
    endpoint_uri: []u8,
    timeout_secs: u64,
    max_decoding_message_size: usize,
    fn init(alloc: std.mem.Allocator, kind: ChannelEndpointKind, uri: &[]u8): !BuildkitChannel;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ControlSolveRequest {
    ref_id: &[]u8,
    session_id: &[]u8,
    frontend: &[]u8,
    exporter: &[]u8,
    frontend_attrs: &[]OwnedAttrPair,
    exporter_attrs: &[]OwnedAttrPair,
    cache_imports: &[]CacheOptionsEntry,
    cache_exports: &[]CacheOptionsEntry,
    entitlements: &[]&[]u8,
    has_definition: bool,
}

export class ControlSolveResponse {
    exporter_response: std.ArrayList(OwnedAttrPair),
    fn init(): ControlSolveResponse;
    fn getAttr(key: &[]u8): (&[]u8)?;
    fn containerImageDigest(): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class StatusVertex {
    digest: &[]u8,
    name: &[]u8,
    cached: bool,
    started_unix_ns: i64?,
    completed_unix_ns: i64?,
    error_msg: (&[]u8)?,
    fn isCompleted(): bool;
    fn hasError(): bool;
    fn durationMs(): i64?;
}

export class StatusVertexProgress {
    id: &[]u8,
    vertex_digest: &[]u8,
    name: &[]u8,
    current: i64,
    total: i64,
    fn percentComplete(): f64;
}

export class StatusVertexLog {
    vertex_digest: &[]u8,
    stream: i64,
    msg: &[]u8,
}

export class BuildkitStatusUpdate {
    vertexes: std.ArrayList(StatusVertex),
    statuses: std.ArrayList(StatusVertexProgress),
    logs: std.ArrayList(StatusVertexLog),
    fn init(): BuildkitStatusUpdate;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildkitWorkerRecord {
    id: &[]u8,
    labels: &[]StringPair,
    platforms: &[]&[]u8,
    buildkit_version: &[]u8,
}

export class BuildkitDaemonInfo {
    package: &[]u8,
    version: &[]u8,
    revision: &[]u8,
}

export class BuildkitDiskUsageOptions {
    filter: &[]&[]u8,
}

export class BuildkitUsageRecord {
    id: &[]u8,
    mutable: bool,
    in_use: bool,
    size: i64,
    description: &[]u8,
    usage_count: i64,
    shared: bool,
}

export class BuildkitPruneOptions {
    filter: &[]&[]u8,
    all: bool,
    keep_duration_ns: i64,
    keep_bytes: i64,
}

export class BuildkitControlClient {
    channel: BuildkitChannel,
    fn init(channel: BuildkitChannel): BuildkitControlClient;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn validateSolveRequest(req: &ControlSolveRequest): GrpcError;
    fn endpointUri(): &[]u8;
}

export enum DockerfileInstructionKind {
    From,
    Arg,
    Env,
    Label,
    Expose,
    Run,
    Copy,
    Add,
    Workdir,
    User,
    Volume,
    Cmd,
    Entrypoint,
    Healthcheck,
    Shell,
    Stopsignal,
    Onbuild,
    Unknown
}

export class DockerfileInstruction {
    line_number: usize,
    kind: DockerfileInstructionKind,
    keyword: []u8,
    rest: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DockerfileStage {
    index: usize,
    base_image: []u8,
    alias: ([]u8)?,
    platform: ([]u8)?,
    start_line: usize,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ParsedDockerfile {
    syntax_directive: ([]u8)?,
    escape_char: u8,
    stages: std.ArrayList(DockerfileStage),
    instructions: std.ArrayList(DockerfileInstruction),
    fn init(): ParsedDockerfile;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn stageCount(): usize;
    fn instructionCount(): usize;
    fn findStageIndex(alias: &[]u8): usize?;
}

export fn parseDockerfile(alloc: std.mem.Allocator, text: &[]u8): !ParsedDockerfile;
export fn resolveDockerignorePathAlloc(alloc: std.mem.Allocator, context_dir: &[]u8, dockerfile_rel: &[]u8): !([]u8)?;
export class BuildkitdTlsConfig {
    ca_cert_path: (&[]u8)?,
    client_cert_path: (&[]u8)?,
    client_key_path: (&[]u8)?,
    server_name: (&[]u8)?,
}

export class BuildkitDaemonDriver {
    endpoint_uri: []u8,
    endpoint_kind: ChannelEndpointKind,
    timeout_secs: u64,
    tls: BuildkitdTlsConfig?,
    fn init(alloc: std.mem.Allocator, uri: &[]u8): !BuildkitDaemonResult;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setTls(_: auto, tls: BuildkitdTlsConfig);
    fn setTimeoutSecs(_: auto, secs: u64);
    fn driverKind(): DriverKind;
    fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient;
    fn validateSolveRequest(req: &DefinitionSolveRequest): GrpcError;
}

export class BuildkitDaemonResult {
    ok: bool,
    driver: BuildkitDaemonDriver,
    err: GrpcError,
}

export enum DockerContainerLifecycle {
    Persistent,
    Ephemeral
}

export class DockerContainerRemoveOptions {
    keep_state: bool,
    force: bool,
    fn init(): DockerContainerRemoveOptions;
    fn withKeepState(keep: bool): DockerContainerRemoveOptions;
    fn withForce(force: bool): DockerContainerRemoveOptions;
}

export class DockerContainerBuilder {
    docker: &Docker,
    container_name: &[]u8,
    image: &[]u8,
    network_mode: (&[]u8)?,
    cgroup_parent: (&[]u8)?,
    env_vars: std.ArrayList([]const u8),
    buildkitd_args: std.ArrayList([]const u8),
    entitlements: std.ArrayList(Entitlement),
    timeout_secs: u64,
    lifecycle: DockerContainerLifecycle,
    state_volume_name: (&[]u8)?,
    fn init(docker: &Docker): DockerContainerBuilder;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setName(_: auto, name: &[]u8);
    fn setImage(_: auto, image: &[]u8);
    fn setNetwork(_: auto, net: &[]u8);
    fn setCgroupParent(_: auto, cgroup_parent: &[]u8);
    fn setTimeoutSecs(_: auto, secs: u64);
    fn setLifecycle(_: auto, lc: DockerContainerLifecycle);
    fn setStateVolumeName(_: auto, vol: &[]u8);
    fn addEnv(_: auto, alloc: std.mem.Allocator, entry: &[]u8): !void;
    fn addArg(_: auto, alloc: std.mem.Allocator, arg: &[]u8): !void;
    fn allowEntitlement(_: auto, alloc: std.mem.Allocator, ent: Entitlement): !void;
    fn fullContainerNameAlloc(alloc: std.mem.Allocator): ![]u8;
    fn buildCommandArgsAlloc(alloc: std.mem.Allocator): !std.ArrayList([]u8);
    fn buildBootstrapCreateRequest(alloc: std.mem.Allocator): !BuildRequestResult;
    fn buildDriverHandleAlloc(alloc: std.mem.Allocator): !DockerContainerDriver;
}

export class DockerContainerDriver {
    docker: &Docker,
    container_name: []u8,
    image: []u8,
    lifecycle: DockerContainerLifecycle,
    timeout_secs: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn name(): &[]u8;
    fn driverKind(): DriverKind;
    fn buildStartRequest(alloc: std.mem.Allocator): !BuildRequestResult;
    fn buildStopRequest(alloc: std.mem.Allocator): !BuildRequestResult;
    fn buildRemoveRequest(alloc: std.mem.Allocator, options: DockerContainerRemoveOptions): !BuildRequestResult;
    fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient;
}

export enum GatewayResolveMode {
    Default,
    ForcePull,
    PreferLocal
}

export class GatewayResolveImageConfigRequest {
    image_ref: &[]u8,
    platform: ImageBuildPlatform?,
    resolve_mode: GatewayResolveMode,
    log_name: (&[]u8)?,
    fn init(image_ref: &[]u8): GatewayResolveImageConfigRequest;
}

export class GatewayResolveImageConfigResponse {
    digest: []u8,
    config_json: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GatewayReadFileRequest {
    ref_id: &[]u8,
    file_path: &[]u8,
    offset: i64,
    length: i64,
}

export class GatewayStatFileRequest {
    ref_id: &[]u8,
    path: &[]u8,
    follow_links: bool,
}

export class GatewayReadDirRequest {
    ref_id: &[]u8,
    path: &[]u8,
    include_pattern: (&[]u8)?,
}

export enum GatewayMountType {
    Bind = 0,
    Secret = 1,
    Ssh = 2,
    Cache = 3,
    Tmpfs = 4
}

export class GatewayMount {
    input_ref: &[]u8,
    dest: &[]u8,
    selector: &[]u8,
    readonly: bool,
    mount_type: GatewayMountType,
}

export class GatewayNewContainerRequest {
    container_id: &[]u8,
    mounts: &[]GatewayMount,
    network_mode: &[]u8,
    platform: ImageBuildPlatform?,
}

export class GatewayExecRequest {
    container_id: &[]u8,
    process_id: &[]u8,
    args: &[]&[]u8,
    env: &[]&[]u8,
    cwd: &[]u8,
    user: (&[]u8)?,
    tty: bool,
}

export class GatewaySolveRequest {
    definition: LlbDefinition?,
    frontend: (&[]u8)?,
    frontend_opt: &[]StringPair,
    allow_result_return: bool,
    allow_result_array_ref: bool,
    evaluate: bool,
    fn validate(): GrpcError;
}

export class GatewayResult {
    ref_id: ([]u8)?,
    metadata: std.ArrayList(OwnedAttrPair),
    multi_platform_refs: std.ArrayList(OwnedAttrPair),
    fn init(): GatewayResult;
    fn setRef(_: auto, alloc: std.mem.Allocator, ref_id: &[]u8): !void;
    fn addMetadata(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn addPlatformRef(_: auto, alloc: std.mem.Allocator, platform: &[]u8, ref_id: &[]u8): !void;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class GatewayContext {
    build_id: []u8,
    session_id: []u8,
    opts: std.ArrayList(OwnedAttrPair),
    active_containers: usize,
    fn init(alloc: std.mem.Allocator, build_id: &[]u8, session_id: &[]u8): !GatewayContext;
    fn setOpt(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn getOpt(key: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class MobyDriver {
    docker: &Docker,
    grpc_endpoint: &[]u8,
    session_endpoint: &[]u8,
    fn init(docker: &Docker): MobyDriver;
    fn driverKind(): DriverKind;
    fn buildGrpcUpgradeRequest(alloc: std.mem.Allocator): !BuildRequestResult;
    fn buildSessionUpgradeRequest(alloc: std.mem.Allocator, session: &BuildkitSession): !BuildRequestResult;
    fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient;
    fn validateSolveRequest(req: &DefinitionSolveRequest): GrpcError;
}

export enum Entitlement {
    NetworkHost,
    SecurityInsecure,
    Device
}

export enum ImageExporterKind {
    Oci,
    Docker,
    Image,
    Local,
    None
}

export class DefinitionExporter {
    kind: ImageExporterKind,
    dest_path: (&[]u8)?,
    image_name: (&[]u8)?,
    push: bool,
    oci_mediatypes: bool,
    fn none(): DefinitionExporter;
    fn localDir(dest_path: &[]u8): DefinitionExporter;
    fn ociTar(name: &[]u8, dest_path: &[]u8): DefinitionExporter;
    fn dockerTar(name: &[]u8, dest_path: &[]u8): DefinitionExporter;
    fn registryImage(name: &[]u8, push: bool): DefinitionExporter;
}

export class LocalMount {
    name: &[]u8,
    host_path: &[]u8,
}

export class SolveCredential {
    host: &[]u8,
    credentials: DockerCredentials,
}

export class SolveSecret {
    id: &[]u8,
    source: SecretSource,
}

export class SolveSshAgent {
    id: &[]u8,
    source: SshAgentSource,
}

export class DefinitionSolveOptions {
    cache_to: std.ArrayList(CacheOptionsEntry),
    cache_from: std.ArrayList(CacheOptionsEntry),
    credentials: std.ArrayList(SolveCredential),
    secrets: std.ArrayList(SolveSecret),
    ssh_agents: std.ArrayList(SolveSshAgent),
    ssh_enabled: bool,
    entitlements: std.ArrayList(Entitlement),
    timeout_secs: u64?,
    max_files: u64?,
    max_bytes: u64?,
    local_mounts: std.ArrayList(LocalMount),
    fn init(): DefinitionSolveOptions;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addCacheTo(_: auto, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void;
    fn addCacheFrom(_: auto, alloc: std.mem.Allocator, entry: CacheOptionsEntry): !void;
    fn addCredential(_: auto, alloc: std.mem.Allocator, host: &[]u8, creds: DockerCredentials): !void;
    fn addSecret(_: auto, alloc: std.mem.Allocator, id: &[]u8, source: SecretSource): !void;
    fn enableSsh(_: auto, enabled: bool);
    fn setSshAgent(_: auto, alloc: std.mem.Allocator, id: (&[]u8)?, source: SshAgentSource): !void;
    fn addEntitlement(_: auto, alloc: std.mem.Allocator, ent: Entitlement): !void;
    fn setTimeoutSecs(_: auto, secs: u64);
    fn setMaxFiles(_: auto, max_files: u64);
    fn setMaxBytes(_: auto, max_bytes: u64);
    fn addLocalMount(_: auto, alloc: std.mem.Allocator, name: &[]u8, host_path: &[]u8): !void;
}

export class LlbDefinition {
    ops: std.ArrayList([]u8),
    fn init(): LlbDefinition;
    fn addOpBytes(_: auto, alloc: std.mem.Allocator, op_proto: &[]u8): !void;
    fn opCount(): usize;
    fn isEmpty(): bool;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DefinitionSolveRequest {
    definition: LlbDefinition,
    exporter: DefinitionExporter,
    options: DefinitionSolveOptions,
    build_ref: BuildRef?,
    fn init(definition: LlbDefinition, exporter: DefinitionExporter): DefinitionSolveRequest;
    fn setBuildRef(_: auto, ref_id: BuildRef);
    fn validate(): GrpcError;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DefinitionSolveResult {
    build_ref: BuildRef,
    exporter_response: std.ArrayList(OwnedAttrPair),
    fn getExporterAttr(key: &[]u8): (&[]u8)?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum DriverKind {
    Moby,
    BuildkitDaemon,
    DockerContainer
}

export enum GrpcErrorKind {
    None,
    TonicStatus,
    TonicTransport,
    InvalidUri,
    SessionError,
    DockerError,
    IoError,
    AuthError,
    SshError,
    InvalidConfig,
    Timeout,
    DriverError,
    FileSyncError,
    LimitExceeded,
    GatewayError,
    ExportError,
    Cancelled
}

export class GrpcError {
    kind: GrpcErrorKind,
    message: &[]u8,
    grpc_code: i32,
    owned_message: bool,
    fn ok(): GrpcError;
    fn init(kind: GrpcErrorKind, message: &[]u8): GrpcError;
    fn tonicStatus(code: i32, message: &[]u8): GrpcError;
    fn fromDocker(err: BollardError): GrpcError;
    fn invalidConfig(msg: &[]u8): GrpcError;
    fn ioError(msg: &[]u8): GrpcError;
    fn sessionError(msg: &[]u8): GrpcError;
    fn driverError(msg: &[]u8): GrpcError;
    fn fileSyncError(msg: &[]u8): GrpcError;
    fn limitExceeded(msg: &[]u8): GrpcError;
    fn gatewayError(msg: &[]u8): GrpcError;
    fn exportError(msg: &[]u8): GrpcError;
    fn timeout(msg: &[]u8): GrpcError;
    fn cancelled(msg: &[]u8): GrpcError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn formatAlloc(alloc: std.mem.Allocator): ![]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export enum GrpcAuthErrorKind {
    None,
    CredentialsNotFound,
    InvalidCredentials,
    TokenFetchFailed,
    Unauthorized,
    IoError,
    ConfigParseError
}

export class GrpcAuthError {
    kind: GrpcAuthErrorKind,
    host: &[]u8,
    message: &[]u8,
    fn ok(): GrpcAuthError;
    fn notFound(host: &[]u8): GrpcAuthError;
    fn invalidCredentials(host: &[]u8, msg: &[]u8): GrpcAuthError;
    fn unauthorized(host: &[]u8, msg: &[]u8): GrpcAuthError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn toGrpcError(): GrpcError;
}

export enum GrpcSshErrorKind {
    None,
    AgentNotConfigured,
    SocketNotFound,
    SocketConnectFailed,
    UnknownSshId,
    InvalidKeyFile,
    ProtocolError,
    IoError
}

export class GrpcSshError {
    kind: GrpcSshErrorKind,
    id: &[]u8,
    message: &[]u8,
    fn ok(): GrpcSshError;
    fn unknownId(id: &[]u8): GrpcSshError;
    fn socketNotFound(path: &[]u8): GrpcSshError;
    fn protocolError(msg: &[]u8): GrpcSshError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn toGrpcError(): GrpcError;
}

export enum ImageExporterOCIOutputCompression {
    Uncompressed,
    Gzip,
    EStargz,
    Zstd
}

export enum ImageExporterFormat {
    Oci,
    Docker
}

export class ImageExporterOutput {
    name: &[]u8,
    format: ImageExporterFormat,
    compression: ImageExporterOCIOutputCompression?,
    compression_level: u8?,
    force_compression: bool,
    oci_mediatypes: bool?,
    annotations: std.ArrayList(StringPair),
    image_config_json: (&[]u8)?,
    tar: bool,
    fn init(name: &[]u8): ImageExporterOutput;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setFormat(_: auto, fmt: ImageExporterFormat);
    fn setCompression(_: auto, comp: ImageBuildOutputCompression);
    fn setCompressionLevel(_: auto, level: u8);
    fn setForceCompression(_: auto, force: bool);
    fn setOciMediatypes(_: auto, enabled: bool);
    fn addAnnotation(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn setImageConfigJson(_: auto, config_json: &[]u8);
    fn toExporterAttrsAlloc(alloc: std.mem.Allocator): !std.ArrayList(OwnedAttrPair);
    fn intoRequest(dest_path: &[]u8): ImageExporterRequest;
}

export class ImageExporterRequest {
    output: ImageExporterOutput,
    dest_path: &[]u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn exporterName(): &[]u8;
}

export enum DiffCopyPacketType {
    PacketStat = 0,
    PacketReq = 1,
    PacketData = 2,
    PacketFin = 3,
    PacketErr = 4
}

export class DiffCopyPacket {
    packet_type: DiffCopyPacketType,
    id: u32,
    stat_path: ([]u8)?,
    stat_mode: u32,
    stat_size: i64,
    stat_mtime_ns: i64,
    data: []u8,
    fn statPacket(alloc: std.mem.Allocator, entry: &WalkEntry): !DiffCopyPacket;
    fn endOfStatsPacket(): DiffCopyPacket;
    fn reqPacket(entry_id: u32): DiffCopyPacket;
    fn dataPacket(alloc: std.mem.Allocator, entry_id: u32, chunk: &[]u8): !DiffCopyPacket;
    fn finPacket(): DiffCopyPacket;
    fn errPacket(alloc: std.mem.Allocator, msg: &[]u8): !DiffCopyPacket;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class FileSyncDirSource {
    name: []u8,
    root_dir: []u8,
    limits: WalkLimits,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class DiffCopyRequestMeta {
    dir_name: &[]u8,
    include_patterns: &[]&[]u8,
    exclude_patterns: &[]&[]u8,
    follow_paths: &[]&[]u8,
    override_excludes: bool,
}

export class DiffCopySession {
    walk: WalkResult,
    stats_sent: usize,
    finished: bool,
    bytes_sent: u64,
    files_served: u64,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn emitAllStatPacketsAlloc(_: auto, alloc: std.mem.Allocator): !std.ArrayList(DiffCopyPacket);
    fn handleDataRequestAlloc(_: auto, alloc: std.mem.Allocator, entry_id: u32): !std.ArrayList(DiffCopyPacket);
    fn handleFin(_: auto): DiffCopyPacket;
}

export class FileSyncServer {
    dirs: std.ArrayList(FileSyncDirSource),
    default_limits: WalkLimits,
    fn init(default_limits: WalkLimits): FileSyncServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerDir(_: auto, alloc: std.mem.Allocator, name: &[]u8, root_dir: &[]u8): !void;
    fn findDirIndex(name: &[]u8): usize?;
    fn openDiffCopy(alloc: std.mem.Allocator, meta: DiffCopyRequestMeta): !DiffCopyOpenResult;
    fn dirCount(): usize;
}

export class DiffCopyOpenResult {
    ok: bool,
    session: DiffCopySession,
    err: GrpcError,
}

export fn freePacketList(alloc: std.mem.Allocator, list: &mut std.ArrayList(DiffCopyPacket));
export class FsStat {
    path: []u8,
    mode: FileMode,
    uid: u32,
    gid: u32,
    size: i64,
    mod_time_ns: i64,
    link_name: ([]u8)?,
    dev_major: i64,
    dev_minor: i64,
    xattrs: std.ArrayList(XattrPair),
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class XattrPair {
    name: []u8,
    value: []u8,
}

export class WalkEntry {
    id: u32,
    stat: FsStat,
    host_path: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class WalkLimits {
    max_files: u64?,
    max_bytes: u64?,
    fn unlimited(): WalkLimits;
    fn init(max_files: u64?, max_bytes: u64?): WalkLimits;
}

export class WalkCounters {
    files_seen: u64,
    dirs_seen: u64,
    symlinks_seen: u64,
    total_bytes: u64,
    fn checkLimits(limits: WalkLimits): GrpcError;
}

export class WalkOptions {
    include_patterns: &[]&[]u8,
    exclude_patterns: &[]&[]u8,
    follow_paths: &[]&[]u8,
    limits: WalkLimits,
    load_dockerignore: bool,
    dockerignore_filename: &[]u8,
    fn defaultOptions(): WalkOptions;
}

export class WalkResult {
    ok: bool,
    entries: std.ArrayList(WalkEntry),
    counters: WalkCounters,
    err: GrpcError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findByPath(rel_path: &[]u8): usize?;
}

export fn walkDirectory(alloc: std.mem.Allocator, root_dir: &[]u8, options: WalkOptions): !WalkResult;
export fn filterTransferableXattrsAlloc(alloc: std.mem.Allocator, raw: &[]XattrPair): !std.ArrayList(XattrPair);
export fn isTransferableXattr(name: &[]u8): bool;
export class FileMode {
    bits: u32,
    fn fromBits(bits: u32): FileMode;
    fn fromPosixMode(posix_mode: u32): FileMode;
    fn toPosixMode(): u32;
    fn isDir(): bool;
    fn isSymlink(): bool;
    fn isRegular(): bool;
    fn perm(): u32;
    fn contains(flag: u32): bool;
    fn withFlag(flag: u32): FileMode;
}

export class StreamChunk {
    bytes: []u8,
    eof: bool,
    fn data(alloc: std.mem.Allocator, slice: &[]u8): !StreamChunk;
    fn end(): StreamChunk;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class ReaderStream {
    source: &[]u8,
    offset: usize,
    chunk_size: usize,
    fn init(source: &[]u8, chunk_size: usize): ReaderStream;
    fn remaining(): usize;
    fn nextChunk(_: auto): (&[]u8)?;
    fn reset(_: auto);
}

export class IntoAsyncRead {
    chunks: std.ArrayList([]u8),
    chunk_idx: usize,
    byte_offset: usize,
    total_bytes_read: usize,
    closed: bool,
    fn init(): IntoAsyncRead;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn pushChunk(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn markClosed(_: auto);
    fn bufferedBytes(): usize;
    fn read(_: auto, dest: []u8): usize;
    fn readAllAlloc(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class TarExportSink {
    dest_path: (&[]u8)?,
    buffer: std.ArrayList(u8),
    bytes_written: u64,
    finalized: bool,
    fn inMemory(): TarExportSink;
    fn toFile(dest_path: &[]u8): TarExportSink;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeChunk(_: auto, alloc: std.mem.Allocator, data: &[]u8): !void;
    fn finalize(_: auto): GrpcError;
}

export class GrpcFrameHeader {
    compressed: bool,
    length: u32,
    fn encode(out: &mut [5]u8);
    fn decode(buf: &[]u8): GrpcFrameHeader?;
}

export fn encodeGrpcFrameAlloc(alloc: std.mem.Allocator, compressed: bool, payload: &[]u8): ![]u8;
export fn isSafeRelativeExportPath(rel_path: &[]u8): bool;
export enum LlbMountType {
    Bind = 0,
    Secret = 1,
    Ssh = 2,
    Cache = 3,
    Tmpfs = 4
}

export enum LlbCacheSharing {
    Shared = 0,
    Private = 1,
    Locked = 2
}

export class LlbMount {
    input_index: i64,
    selector: &[]u8,
    dest: &[]u8,
    output_index: i64,
    readonly: bool,
    mount_type: LlbMountType,
    cache_id: &[]u8,
    cache_sharing: LlbCacheSharing,
    secret_id: &[]u8,
    ssh_id: &[]u8,
    fn rootMount(): LlbMount;
    fn cacheMount(id: &[]u8, dest: &[]u8, sharing: LlbCacheSharing): LlbMount;
    fn secretMount(id: &[]u8, dest: &[]u8): LlbMount;
    fn sshMount(id: &[]u8, dest: &[]u8): LlbMount;
    fn tmpfsMount(dest: &[]u8): LlbMount;
    fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbCopyAction {
    src: &[]u8,
    dest: &[]u8,
    allow_wildcard: bool,
    create_dest_path: bool,
    follow_symlink: bool,
    dir_copy_contents: bool,
    mode: i32,
    include_patterns: &[]&[]u8,
    exclude_patterns: &[]&[]u8,
    fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMkdirAction {
    path: &[]u8,
    mode: i32,
    make_parents: bool,
    fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbMkfileAction {
    path: &[]u8,
    mode: i32,
    data: &[]u8,
    fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbRmAction {
    path: &[]u8,
    allow_not_found: bool,
    allow_wildcard: bool,
    fn encodeProtoAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbVertexNode {
    digest: []u8,
    op_bytes: []u8,
    description: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class LlbGraph {
    nodes: std.ArrayList(LlbVertexNode),
    fn init(): LlbGraph;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addImageSource(_: auto, alloc: std.mem.Allocator, image_ref: &[]u8, platform: ImageBuildPlatform?): !usize;
    fn addLocalSource(_: auto, alloc: std.mem.Allocator, context_name: &[]u8): !usize;
    fn addExec(_: auto, alloc: std.mem.Allocator, parent_idx: usize, args: &[]&[]u8, env: &[]&[]u8, cwd: &[]u8, user: &[]u8): !usize;
    fn addMkfile(_: auto, alloc: std.mem.Allocator, parent_idx: usize, action: LlbMkfileAction): !usize;
    fn marshalAlloc(alloc: std.mem.Allocator): !LlbDefinition;
    fn nodeCount(): usize;
    fn nodeDigest(idx: usize): (&[]u8)?;
}

export class CompiledPattern {
    exclusion: bool,
    raw: []u8,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class PatternMatcherResult {
    ok: bool,
    has_matcher: bool,
    matcher: PatternMatcher,
    error_msg: &[]u8,
}

export class PatternMatcher {
    patterns: std.ArrayList(CompiledPattern),
    fn empty(): PatternMatcher;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn init(alloc: std.mem.Allocator, raw_patterns: &[]&[]u8): !PatternMatcherResult;
    fn fromDockerignoreText(alloc: std.mem.Allocator, content: &[]u8): !PatternMatcherResult;
    fn matchesOrParent(path: &[]u8): bool;
    fn patternCount(): usize;
    fn hasExclusions(): bool;
}

export fn matchComponent(pattern: &[]u8, value: &[]u8): bool;
export fn cleanPatternAlloc(alloc: std.mem.Allocator, value: &[]u8): ![]u8;
export fn validatePatternSyntax(pattern: &[]u8): bool;
export fn matchPathPattern(pattern: &[]u8, text: &[]u8): bool;
export class ProtoWriter {
    buf: std.ArrayList(u8),
    fn init(): ProtoWriter;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn writeVarint(_: auto, alloc: std.mem.Allocator, value: u64): !void;
    fn writeTag(_: auto, alloc: std.mem.Allocator, field_num: u32, wire_type: u32): !void;
    fn writeU32Field(_: auto, alloc: std.mem.Allocator, field_num: u32, value: u32): !void;
    fn writeI32Field(_: auto, alloc: std.mem.Allocator, field_num: u32, value: i32): !void;
    fn writeI64Field(_: auto, alloc: std.mem.Allocator, field_num: u32, value: i64): !void;
    fn writeBoolField(_: auto, alloc: std.mem.Allocator, field_num: u32, value: bool): !void;
    fn writeBytesField(_: auto, alloc: std.mem.Allocator, field_num: u32, data: &[]u8): !void;
    fn writeStringField(_: auto, alloc: std.mem.Allocator, field_num: u32, text: &[]u8): !void;
    fn writeMapEntryField(_: auto, alloc: std.mem.Allocator, field_num: u32, key: &[]u8, value: &[]u8): !void;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export class ProtoTag {
    field_num: u32,
    wire_type: u32,
}

export class ProtoReader {
    data: &[]u8,
    pos: usize,
    fn init(data: &[]u8): ProtoReader;
    fn isEof(): bool;
    fn readVarint(_: auto): u64?;
    fn readTag(_: auto): ProtoTag?;
    fn readBytes(_: auto): (&[]u8)?;
    fn skipField(_: auto, wire_type: u32): bool;
}

export fn encodeDiffCopyPacketAlloc(alloc: std.mem.Allocator, pkt: &DiffCopyPacket): ![]u8;
export fn decodeDiffCopyPacketAlloc(alloc: std.mem.Allocator, wire: &[]u8): !DiffCopyPacket?;
export class LlbSourceOp {
    identifier: &[]u8,
    attrs: &[]StringPair,
    platform: ImageBuildPlatform?,
    fn dockerImage(image_ref: &[]u8): LlbSourceOp;
    fn localContext(name: &[]u8): LlbSourceOp;
    fn encodeOpAlloc(alloc: std.mem.Allocator): ![]u8;
}

export class LlbExecOp {
    args: &[]&[]u8,
    env: &[]&[]u8,
    cwd: &[]u8,
    user: &[]u8,
    input_digest: &[]u8,
    fn encodeOpAlloc(alloc: std.mem.Allocator): ![]u8;
}

export fn computeLlbOpDigestAlloc(alloc: std.mem.Allocator, op_bytes: &[]u8): ![]u8;
export fn encodeLlbDefinitionAlloc(alloc: std.mem.Allocator, def: &LlbDefinition): ![]u8;
export class ImageRegistryOutput {
    name: &[]u8,
    push: bool,
    push_by_digest: bool,
    insecure_registry: bool,
    dangling_name_prefix: (&[]u8)?,
    name_canonical: bool,
    compression: ImageBuildOutputCompression?,
    compression_level: u8?,
    force_compression: bool,
    oci_mediatypes: bool?,
    unpack: bool?,
    store: bool?,
    annotations: std.ArrayList(StringPair),
    fn init(name: &[]u8): ImageRegistryOutput;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn setPush(_: auto, push: bool);
    fn setPushByDigest(_: auto, enabled: bool);
    fn setInsecureRegistry(_: auto, insecure: bool);
    fn setDanglingNamePrefix(_: auto, prefix: &[]u8);
    fn setNameCanonical(_: auto, canonical: bool);
    fn setCompression(_: auto, comp: ImageBuildOutputCompression);
    fn setCompressionLevel(_: auto, level: u8);
    fn setForceCompression(_: auto, force: bool);
    fn setOciMediatypes(_: auto, enabled: bool);
    fn setUnpack(_: auto, unpack: bool);
    fn setStore(_: auto, store: bool);
    fn addAnnotation(_: auto, alloc: std.mem.Allocator, key: &[]u8, value: &[]u8): !void;
    fn exporterName(): &[]u8;
    fn toExporterAttrsAlloc(alloc: std.mem.Allocator): !std.ArrayList(OwnedAttrPair);
}

export class BuildRef {
    value: []u8,
    fn fromStr(alloc: std.mem.Allocator, s: &[]u8): !BuildRef;
    fn fromSeed(alloc: std.mem.Allocator, seed: u64): !BuildRef;
    fn asStr(): &[]u8;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class RegistryAuthEntry {
    host: []u8,
    creds: DockerCredentials,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CredentialsResponse {
    ok: bool,
    username: &[]u8,
    secret: &[]u8,
    err: GrpcAuthError,
}

export class AuthProvider {
    entries: std.ArrayList(RegistryAuthEntry),
    fn init(): AuthProvider;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn normalizeHost(host: &[]u8): &[]u8;
    fn setCredentials(_: auto, alloc: std.mem.Allocator, host: &[]u8, creds: DockerCredentials): !void;
    fn lookupCredentials(host: &[]u8): CredentialsResponse;
    fn count(): usize;
}

export class SecretEntry {
    id: []u8,
    source: SecretSource,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SecretResolveResult {
    ok: bool,
    data: []u8,
    err: GrpcError,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SecretsProvider {
    entries: std.ArrayList(SecretEntry),
    fn init(): SecretsProvider;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn addSecret(_: auto, alloc: std.mem.Allocator, id: &[]u8, source: SecretSource): !void;
    fn getSecretAlloc(alloc: std.mem.Allocator, id: &[]u8): !SecretResolveResult;
    fn count(): usize;
}

export class BuildkitSession {
    session_id: []u8,
    session_name: []u8,
    shared_key: []u8,
    auth: AuthProvider,
    secrets: SecretsProvider,
    ssh: SshForwardServer,
    filesync: FileSyncServer,
    enable_filesend: bool,
    is_shutdown: bool,
    fn init(alloc: std.mem.Allocator, session_id: &[]u8, session_name: &[]u8, shared_key: &[]u8): !BuildkitSession;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn shutdown(_: auto);
    fn exposedGrpcMethodsAlloc(alloc: std.mem.Allocator): !std.ArrayList([]const u8);
}

export fn computeSharedKeyHexAlloc(alloc: std.mem.Allocator, seed_material: &[]u8): ![]u8;
export class SshAgentBinding {
    id: []u8,
    source: SshAgentSource,
    resolved_socket: ([]u8)?,
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class CheckAgentRequest {
    id: &[]u8,
}

export class CheckAgentResponse {
    ok: bool,
    err: GrpcSshError,
}

export class ForwardAgentFrame {
    data: []u8,
    fn init(alloc: std.mem.Allocator, payload: &[]u8): !ForwardAgentFrame;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class SshForwardServer {
    bindings: std.ArrayList(SshAgentBinding),
    allow_default_env: bool,
    fn init(allow_default_env: bool): SshForwardServer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn registerAgent(_: auto, alloc: std.mem.Allocator, id: (&[]u8)?, source: SshAgentSource): !void;
    fn resolveSocketPathAlloc(alloc: std.mem.Allocator, id: &[]u8): !([]u8)?;
    fn checkAgent(alloc: std.mem.Allocator, req: CheckAgentRequest): !CheckAgentResponse;
    fn bindingCount(): usize;
}

export fn getSshAuthSockAlloc(alloc: std.mem.Allocator): !([]u8)?;
export enum TrackedVertexPhase {
    Pending,
    Running,
    Cached,
    Done,
    Error
}

export class TrackedVertex {
    step_number: usize,
    digest: []u8,
    name: []u8,
    phase: TrackedVertexPhase,
    started_unix_ns: i64?,
    completed_unix_ns: i64?,
    error_msg: ([]u8)?,
    log_lines: std.ArrayList([]u8),
    bytes_transferred: i64,
    fn durationMs(): i64?;
    fn deinit(_: auto, alloc: std.mem.Allocator);
}

export class BuildProgressSummary {
    total_steps: usize,
    completed_steps: usize,
    cached_steps: usize,
    errored_steps: usize,
    total_log_lines: usize,
    total_bytes_transferred: i64,
    fn succeeded(): bool;
}

export class BuildProgressTracker {
    vertices: std.ArrayList(TrackedVertex),
    fn init(): BuildProgressTracker;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn findVertexIndex(digest: &[]u8): usize?;
    fn applyVertex(_: auto, alloc: std.mem.Allocator, v: StatusVertex): !usize;
    fn applyUpdate(_: auto, alloc: std.mem.Allocator, update: &BuildkitStatusUpdate): !void;
    fn summarize(): BuildProgressSummary;
    fn renderPlainAlloc(alloc: std.mem.Allocator): ![]u8;
}

