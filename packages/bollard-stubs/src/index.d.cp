// Type definitions for CP

export class KeyValue {
    key: &[]u8,
    value: &[]u8,
    fn init(k: &[]u8, v: &[]u8): KeyValue;
}

export class FieldDescriptor {
    field_name: &[]u8,
    json_name: &[]u8,
    type_name: &[]u8,
}

export class JsonBuffer {
    buf: std.ArrayList(u8),
    needs_comma: bool,
    fn init(): JsonBuffer;
    fn deinit(_: auto, alloc: std.mem.Allocator);
    fn beginObject(_: auto, alloc: std.mem.Allocator): !void;
    fn endObject(_: auto, alloc: std.mem.Allocator): !void;
    fn writeKey(_: auto, alloc: std.mem.Allocator, key: &[]u8): !void;
    fn writeEscapedString(_: auto, alloc: std.mem.Allocator, s: &[]u8): !void;
    fn writeStringField(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: (&[]u8)?): !void;
    fn writeIntField(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: i64?): !void;
    fn writeBoolField(_: auto, alloc: std.mem.Allocator, key: &[]u8, val: bool?): !void;
    fn toOwnedSlice(_: auto, alloc: std.mem.Allocator): ![]u8;
}

export enum ContainerStateStatusEnum {
    EMPTY,
    CREATED,
    RUNNING,
    PAUSED,
    RESTARTING,
    REMOVING,
    EXITED,
    DEAD
}

export enum EndpointPortConfigProtocolEnum {
    EMPTY,
    TCP,
    UDP,
    SCTP
}

export enum EndpointPortConfigPublishModeEnum {
    EMPTY,
    INGRESS,
    HOST
}

export enum EndpointSpecModeEnum {
    EMPTY,
    VIP,
    DNSRR
}

export enum HealthStatusEnum {
    EMPTY,
    NONE,
    STARTING,
    HEALTHY,
    UNHEALTHY
}

export enum LocalNodeState {
    EMPTY,
    INACTIVE,
    PENDING,
    ACTIVE,
    ERROR,
    LOCKED
}

export enum MountTypeEnum {
    EMPTY,
    BIND,
    VOLUME,
    TMPFS,
    NPIPE
}

export enum MountBindOptionsPropagationEnum {
    EMPTY,
    PRIVATE,
    RPRIVATE,
    SHARED,
    RSHARED,
    SLAVE,
    RSLAVE
}

export enum NodeSpecRoleEnum {
    EMPTY,
    WORKER,
    MANAGER
}

export enum NodeSpecAvailabilityEnum {
    EMPTY,
    ACTIVE,
    PAUSE,
    DRAIN
}

export enum NodeState {
    UNKNOWN,
    DOWN,
    READY,
    DISCONNECTED
}

export enum PluginConfigInterfaceProtocolSchemeEnum {
    EMPTY,
    MOBY_PLUGINS_HTTP_V1
}

export enum PortTypeEnum {
    EMPTY,
    TCP,
    UDP,
    SCTP
}

export enum Reachability {
    UNKNOWN,
    UNREACHABLE,
    REACHABLE
}

export enum RestartPolicyNameEnum {
    EMPTY,
    ALWAYS,
    UNLESS_STOPPED,
    ON_FAILURE,
    NO
}

export enum ServiceSpecRollbackConfigFailureActionEnum {
    EMPTY,
    CONTINUE,
    PAUSE
}

export enum ServiceSpecRollbackConfigOrderEnum {
    EMPTY,
    STOP_FIRST,
    START_FIRST
}

export enum ServiceSpecUpdateConfigFailureActionEnum {
    EMPTY,
    CONTINUE,
    PAUSE,
    ROLLBACK
}

export enum ServiceSpecUpdateConfigOrderEnum {
    EMPTY,
    STOP_FIRST,
    START_FIRST
}

export enum ServiceUpdateStatusStateEnum {
    EMPTY,
    UPDATING,
    PAUSED,
    COMPLETED,
    ROLLBACK_STARTED,
    ROLLBACK_PAUSED,
    ROLLBACK_COMPLETED
}

export enum SwarmSpecCaConfigExternalCAsProtocolEnum {
    EMPTY,
    CFSSL
}

export enum SystemInfoCgroupDriverEnum {
    EMPTY,
    CGROUPFS,
    SYSTEMD,
    NONE
}

export enum SystemInfoCgroupVersionEnum {
    EMPTY,
    _1,
    _2
}

export enum SystemInfoIsolationEnum {
    EMPTY,
    DEFAULT,
    HYPERV,
    PROCESS
}

export enum TaskSpecContainerSpecIsolationEnum {
    EMPTY,
    DEFAULT,
    PROCESS,
    HYPERV
}

export enum TaskSpecRestartPolicyConditionEnum {
    EMPTY,
    NONE,
    ON_FAILURE,
    ANY
}

export enum TaskState {
    NEW,
    ALLOCATED,
    PENDING,
    ASSIGNED,
    ACCEPTED,
    PREPARING,
    READY,
    STARTING,
    RUNNING,
    COMPLETE,
    SHUTDOWN,
    FAILED,
    REJECTED,
    REMOVE,
    ORPHANED
}

export enum VolumeScopeEnum {
    EMPTY,
    LOCAL,
    GLOBAL
}

export enum HostConfigCgroupnsModeEnum {
    EMPTY,
    PRIVATE,
    HOST
}

export enum HostConfigIsolationEnum {
    EMPTY,
    DEFAULT,
    PROCESS,
    HYPERV
}

export class Address {
    addr: (&[]u8)?,
    prefix_len: i64?,
    fn default(): Address;
    fn fieldCount(): usize;
}

export class AuthConfig {
    username: (&[]u8)?,
    password: (&[]u8)?,
    email: (&[]u8)?,
    serveraddress: (&[]u8)?,
    fn default(): AuthConfig;
    fn fieldCount(): usize;
}

export class Body {
    name: (&[]u8)?,
    description: (&[]u8)?,
    value: (&[]&[]u8)?,
    fn default(): Body;
    fn fieldCount(): usize;
}

export class Body2 {
    listen_addr: (&[]u8)?,
    advertise_addr: (&[]u8)?,
    data_path_addr: (&[]u8)?,
    remote_addrs: (&[]&[]u8)?,
    join_token: (&[]u8)?,
    fn default(): Body2;
    fn fieldCount(): usize;
}

export class Body3 {
    unlock_key: (&[]u8)?,
    fn default(): Body3;
    fn fieldCount(): usize;
}

export class BuildCache {
    id: (&[]u8)?,
    parent: (&[]u8)?,
    typ: (&[]u8)?,
    description: (&[]u8)?,
    in_use: bool?,
    shared: bool?,
    size: i64?,
    created_at: (&[]u8)?,
    last_used_at: (&[]u8)?,
    usage_count: i64?,
    fn default(): BuildCache;
    fn fieldCount(): usize;
}

export class BuildPruneResponse {
    caches_deleted: (&[]&[]u8)?,
    space_reclaimed: i64?,
    fn default(): BuildPruneResponse;
    fn fieldCount(): usize;
}

export class Commit {
    id: (&[]u8)?,
    expected: (&[]u8)?,
    fn default(): Commit;
    fn fieldCount(): usize;
}

export class Container1 {
    container: (&[]u8)?,
    force: bool?,
    fn default(): Container1;
    fn fieldCount(): usize;
}

export class ContainerChangeResponseItem {
    path: &[]u8,
    kind: i64,
    fn default(): ContainerChangeResponseItem;
    fn fieldCount(): usize;
}

export class ContainerCreateResponse {
    id: &[]u8,
    warnings: &[]&[]u8,
    fn default(): ContainerCreateResponse;
    fn fieldCount(): usize;
}

export class ContainerPruneResponse {
    containers_deleted: (&[]&[]u8)?,
    space_reclaimed: i64?,
    fn default(): ContainerPruneResponse;
    fn fieldCount(): usize;
}

export class ContainerSummaryInnerHostConfig {
    network_mode: (&[]u8)?,
    fn default(): ContainerSummaryInnerHostConfig;
    fn fieldCount(): usize;
}

export class ContainerSummaryInnerNetworkSettings {
    networks: (&[]KeyValue)?,
    fn default(): ContainerSummaryInnerNetworkSettings;
    fn fieldCount(): usize;
}

export class ContainerTopResponse {
    titles: (&[]&[]u8)?,
    processes: (&[]&[]&[]u8)?,
    fn default(): ContainerTopResponse;
    fn fieldCount(): usize;
}

export class ContainerUpdateResponse {
    warnings: (&[]&[]u8)?,
    fn default(): ContainerUpdateResponse;
    fn fieldCount(): usize;
}

export class ContainerWaitResponseError {
    message: (&[]u8)?,
    fn default(): ContainerWaitResponseError;
    fn fieldCount(): usize;
}

export class DeviceMapping {
    path_on_host: (&[]u8)?,
    path_in_container: (&[]u8)?,
    cgroup_permissions: (&[]u8)?,
    fn default(): DeviceMapping;
    fn fieldCount(): usize;
}

export class DeviceRequest {
    driver: (&[]u8)?,
    count: i64?,
    device_ids: (&[]&[]u8)?,
    capabilities: (&[]&[]&[]u8)?,
    options: (&[]KeyValue)?,
    fn default(): DeviceRequest;
    fn fieldCount(): usize;
}

export class DistributionInspectResponseDescriptor {
    media_type: (&[]u8)?,
    size: i64?,
    digest: (&[]u8)?,
    ur_ls: (&[]&[]u8)?,
    fn default(): DistributionInspectResponseDescriptor;
    fn fieldCount(): usize;
}

export class DistributionInspectResponsePlatforms {
    architecture: (&[]u8)?,
    os: (&[]u8)?,
    os_version: (&[]u8)?,
    os_features: (&[]&[]u8)?,
    variant: (&[]u8)?,
    features: (&[]&[]u8)?,
    fn default(): DistributionInspectResponsePlatforms;
    fn fieldCount(): usize;
}

export class Driver {
    name: &[]u8,
    options: (&[]KeyValue)?,
    fn default(): Driver;
    fn fieldCount(): usize;
}

export class EndpointIpamConfig {
    ipv4_address: (&[]u8)?,
    ipv6_address: (&[]u8)?,
    link_local_i_ps: (&[]&[]u8)?,
    fn default(): EndpointIpamConfig;
    fn fieldCount(): usize;
}

export class EndpointPortConfig {
    name: (&[]u8)?,
    protocol: EndpointPortConfigProtocolEnum?,
    target_port: i64?,
    published_port: i64?,
    publish_mode: EndpointPortConfigPublishModeEnum?,
    fn default(): EndpointPortConfig;
    fn fieldCount(): usize;
}

export class EngineDescriptionPlugins {
    typ: (&[]u8)?,
    name: (&[]u8)?,
    fn default(): EngineDescriptionPlugins;
    fn fieldCount(): usize;
}

export class ErrorDetail {
    code: i64?,
    message: (&[]u8)?,
    fn default(): ErrorDetail;
    fn fieldCount(): usize;
}

export class ErrorResponse {
    message: &[]u8,
    fn default(): ErrorResponse;
    fn fieldCount(): usize;
}

export class ExecConfig {
    attach_stdin: bool?,
    attach_stdout: bool?,
    attach_stderr: bool?,
    detach_keys: (&[]u8)?,
    tty: bool?,
    env: (&[]&[]u8)?,
    cmd: (&[]&[]u8)?,
    privileged: bool?,
    user: (&[]u8)?,
    working_dir: (&[]u8)?,
    fn default(): ExecConfig;
    fn fieldCount(): usize;
}

export class ExecStartConfig {
    detach: bool?,
    tty: bool?,
    fn default(): ExecStartConfig;
    fn fieldCount(): usize;
}

export class GenericResourcesInnerDiscreteResourceSpec {
    kind: (&[]u8)?,
    value: i64?,
    fn default(): GenericResourcesInnerDiscreteResourceSpec;
    fn fieldCount(): usize;
}

export class GenericResourcesInnerNamedResourceSpec {
    kind: (&[]u8)?,
    value: (&[]u8)?,
    fn default(): GenericResourcesInnerNamedResourceSpec;
    fn fieldCount(): usize;
}

export class GraphDriverData {
    name: &[]u8,
    data: &[]KeyValue,
    fn default(): GraphDriverData;
    fn fieldCount(): usize;
}

export class HealthConfig {
    test_: (&[]&[]u8)?,
    interval: i64?,
    timeout: i64?,
    retries: i64?,
    start_period: i64?,
    fn default(): HealthConfig;
    fn fieldCount(): usize;
}

export class HealthcheckResult {
    start: (&[]u8)?,
    end: (&[]u8)?,
    exit_code: i64?,
    output: (&[]u8)?,
    fn default(): HealthcheckResult;
    fn fieldCount(): usize;
}

export class HistoryResponseItem {
    id: &[]u8,
    created: i64,
    created_by: &[]u8,
    tags: &[]&[]u8,
    size: i64,
    comment: &[]u8,
    fn default(): HistoryResponseItem;
    fn fieldCount(): usize;
}

export class HostConfigLogConfig {
    typ: (&[]u8)?,
    config: (&[]KeyValue)?,
    fn default(): HostConfigLogConfig;
    fn fieldCount(): usize;
}

export class IdResponse {
    id: &[]u8,
    fn default(): IdResponse;
    fn fieldCount(): usize;
}

export class ImageDeleteResponseItem {
    untagged: (&[]u8)?,
    deleted: (&[]u8)?,
    fn default(): ImageDeleteResponseItem;
    fn fieldCount(): usize;
}

export class ImageId {
    id: (&[]u8)?,
    fn default(): ImageId;
    fn fieldCount(): usize;
}

export class ImageMetadata {
    last_tag_time: (&[]u8)?,
    fn default(): ImageMetadata;
    fn fieldCount(): usize;
}

export class ImageRootFs {
    typ: &[]u8,
    layers: (&[]&[]u8)?,
    base_layer: (&[]u8)?,
    fn default(): ImageRootFs;
    fn fieldCount(): usize;
}

export class ImageSearchResponseItem {
    description: (&[]u8)?,
    is_official: bool?,
    is_automated: bool?,
    name: (&[]u8)?,
    star_count: i64?,
    fn default(): ImageSearchResponseItem;
    fn fieldCount(): usize;
}

export class ImageSummary {
    id: &[]u8,
    parent_id: &[]u8,
    repo_tags: &[]&[]u8,
    repo_digests: &[]&[]u8,
    created: i64,
    size: i64,
    shared_size: i64,
    virtual_size: i64,
    labels: &[]KeyValue,
    containers: i64,
    fn default(): ImageSummary;
    fn fieldCount(): usize;
}

export class IndexInfo {
    name: (&[]u8)?,
    mirrors: (&[]&[]u8)?,
    secure: bool?,
    official: bool?,
    fn default(): IndexInfo;
    fn fieldCount(): usize;
}

export class Ipam {
    driver: (&[]u8)?,
    config: (&[]&[]KeyValue)?,
    options: (&[]KeyValue)?,
    fn default(): Ipam;
    fn fieldCount(): usize;
}

export class JoinTokens {
    worker: (&[]u8)?,
    manager: (&[]u8)?,
    fn default(): JoinTokens;
    fn fieldCount(): usize;
}

export class Limit {
    nano_cp_us: i64?,
    memory_bytes: i64?,
    pids: i64?,
    fn default(): Limit;
    fn fieldCount(): usize;
}

export class ManagerStatus {
    leader: bool?,
    reachability: Reachability?,
    addr: (&[]u8)?,
    fn default(): ManagerStatus;
    fn fieldCount(): usize;
}

export class MountBindOptions {
    propagation: MountBindOptionsPropagationEnum?,
    non_recursive: bool?,
    fn default(): MountBindOptions;
    fn fieldCount(): usize;
}

export class MountPoint {
    typ: (&[]u8)?,
    name: (&[]u8)?,
    source: (&[]u8)?,
    destination: (&[]u8)?,
    driver: (&[]u8)?,
    mode: (&[]u8)?,
    rw: bool?,
    propagation: (&[]u8)?,
    fn default(): MountPoint;
    fn fieldCount(): usize;
}

export class MountTmpfsOptions {
    size_bytes: i64?,
    mode: i64?,
    fn default(): MountTmpfsOptions;
    fn fieldCount(): usize;
}

export class MountVolumeOptionsDriverConfig {
    name: (&[]u8)?,
    options: (&[]KeyValue)?,
    fn default(): MountVolumeOptionsDriverConfig;
    fn fieldCount(): usize;
}

export class NetworkAttachmentConfig {
    target: (&[]u8)?,
    aliases: (&[]&[]u8)?,
    driver_opts: (&[]KeyValue)?,
    fn default(): NetworkAttachmentConfig;
    fn fieldCount(): usize;
}

export class NetworkContainer {
    name: (&[]u8)?,
    endpoint_id: (&[]u8)?,
    mac_address: (&[]u8)?,
    ipv4_address: (&[]u8)?,
    ipv6_address: (&[]u8)?,
    fn default(): NetworkContainer;
    fn fieldCount(): usize;
}

export class NetworkCreateResponse {
    id: (&[]u8)?,
    warning: (&[]u8)?,
    fn default(): NetworkCreateResponse;
    fn fieldCount(): usize;
}

export class NetworkPruneResponse {
    networks_deleted: (&[]&[]u8)?,
    fn default(): NetworkPruneResponse;
    fn fieldCount(): usize;
}

export class NetworkingConfig {
    endpoints_config: (&[]KeyValue)?,
    fn default(): NetworkingConfig;
    fn fieldCount(): usize;
}

export class NodeSpec {
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    role: NodeSpecRoleEnum?,
    availability: NodeSpecAvailabilityEnum?,
    fn default(): NodeSpec;
    fn fieldCount(): usize;
}

export class NodeStatus {
    state: NodeState?,
    message: (&[]u8)?,
    addr: (&[]u8)?,
    fn default(): NodeStatus;
    fn fieldCount(): usize;
}

export class ObjectVersion {
    index: u64?,
    fn default(): ObjectVersion;
    fn fieldCount(): usize;
}

export class PeerNode {
    node_id: (&[]u8)?,
    addr: (&[]u8)?,
    fn default(): PeerNode;
    fn fieldCount(): usize;
}

export class Platform {
    architecture: (&[]u8)?,
    os: (&[]u8)?,
    fn default(): Platform;
    fn fieldCount(): usize;
}

export class PluginConfigArgs {
    name: &[]u8,
    description: &[]u8,
    settable: &[]&[]u8,
    value: &[]&[]u8,
    fn default(): PluginConfigArgs;
    fn fieldCount(): usize;
}

export class PluginConfigNetwork {
    typ: &[]u8,
    fn default(): PluginConfigNetwork;
    fn fieldCount(): usize;
}

export class PluginConfigRootfs {
    typ: (&[]u8)?,
    diff_ids: (&[]&[]u8)?,
    fn default(): PluginConfigRootfs;
    fn fieldCount(): usize;
}

export class PluginConfigUser {
    uid: u32?,
    gid: u32?,
    fn default(): PluginConfigUser;
    fn fieldCount(): usize;
}

export class PluginDevice {
    name: &[]u8,
    description: &[]u8,
    settable: &[]&[]u8,
    path: &[]u8,
    fn default(): PluginDevice;
    fn fieldCount(): usize;
}

export class PluginEnv {
    name: &[]u8,
    description: &[]u8,
    settable: &[]&[]u8,
    value: &[]u8,
    fn default(): PluginEnv;
    fn fieldCount(): usize;
}

export class PluginInterfaceType {
    prefix: &[]u8,
    capability: &[]u8,
    version: &[]u8,
    fn default(): PluginInterfaceType;
    fn fieldCount(): usize;
}

export class PluginMount {
    name: &[]u8,
    description: &[]u8,
    settable: &[]&[]u8,
    source: &[]u8,
    destination: &[]u8,
    typ: &[]u8,
    options: &[]&[]u8,
    fn default(): PluginMount;
    fn fieldCount(): usize;
}

export class PluginPrivilegeItem {
    name: (&[]u8)?,
    description: (&[]u8)?,
    value: (&[]&[]u8)?,
    fn default(): PluginPrivilegeItem;
    fn fieldCount(): usize;
}

export class PluginsInfo {
    volume: (&[]&[]u8)?,
    network: (&[]&[]u8)?,
    authorization: (&[]&[]u8)?,
    log: (&[]&[]u8)?,
    fn default(): PluginsInfo;
    fn fieldCount(): usize;
}

export class Port {
    ip: (&[]u8)?,
    private_port: i64,
    public_port: i64?,
    typ: PortTypeEnum?,
    fn default(): Port;
    fn fieldCount(): usize;
}

export class PortBinding {
    host_ip: (&[]u8)?,
    host_port: (&[]u8)?,
    fn default(): PortBinding;
    fn fieldCount(): usize;
}

export class ProcessConfig {
    privileged: bool?,
    user: (&[]u8)?,
    tty: bool?,
    entrypoint: (&[]u8)?,
    arguments: (&[]&[]u8)?,
    fn default(): ProcessConfig;
    fn fieldCount(): usize;
}

export class ProgressDetail {
    current: i64?,
    total: i64?,
    fn default(): ProgressDetail;
    fn fieldCount(): usize;
}

export class RegistryServiceConfig {
    allow_nondistributable_artifacts_cid_rs: (&[]&[]u8)?,
    allow_nondistributable_artifacts_hostnames: (&[]&[]u8)?,
    insecure_registry_cid_rs: (&[]&[]u8)?,
    index_configs: (&[]KeyValue)?,
    mirrors: (&[]&[]u8)?,
    fn default(): RegistryServiceConfig;
    fn fieldCount(): usize;
}

export class ResourceObject {
    nano_cp_us: i64?,
    memory_bytes: i64?,
    generic_resources: (&[]u8)?,
    fn default(): ResourceObject;
    fn fieldCount(): usize;
}

export class ResourcesBlkioWeightDevice {
    path: (&[]u8)?,
    weight: usize?,
    fn default(): ResourcesBlkioWeightDevice;
    fn fieldCount(): usize;
}

export class ResourcesUlimits {
    name: (&[]u8)?,
    soft: i64?,
    hard: i64?,
    fn default(): ResourcesUlimits;
    fn fieldCount(): usize;
}

export class RestartPolicy {
    name: RestartPolicyNameEnum?,
    maximum_retry_count: i64?,
    fn default(): RestartPolicy;
    fn fieldCount(): usize;
}

export class Runtime {
    path: (&[]u8)?,
    runtime_args: (&[]&[]u8)?,
    fn default(): Runtime;
    fn fieldCount(): usize;
}

export class ServiceCreateResponse {
    id: (&[]u8)?,
    warning: (&[]u8)?,
    fn default(): ServiceCreateResponse;
    fn fieldCount(): usize;
}

export class ServiceEndpointVirtualIPs {
    network_id: (&[]u8)?,
    addr: (&[]u8)?,
    fn default(): ServiceEndpointVirtualIPs;
    fn fieldCount(): usize;
}

export class ServiceServiceStatus {
    running_tasks: u64?,
    desired_tasks: u64?,
    completed_tasks: u64?,
    fn default(): ServiceServiceStatus;
    fn fieldCount(): usize;
}

export class ServiceSpecModeReplicated {
    replicas: i64?,
    fn default(): ServiceSpecModeReplicated;
    fn fieldCount(): usize;
}

export class ServiceSpecModeReplicatedJob {
    max_concurrent: i64?,
    total_completions: i64?,
    fn default(): ServiceSpecModeReplicatedJob;
    fn fieldCount(): usize;
}

export class ServiceSpecRollbackConfig {
    parallelism: i64?,
    delay: i64?,
    failure_action: ServiceSpecRollbackConfigFailureActionEnum?,
    monitor: i64?,
    max_failure_ratio: f64?,
    order: ServiceSpecRollbackConfigOrderEnum?,
    fn default(): ServiceSpecRollbackConfig;
    fn fieldCount(): usize;
}

export class ServiceSpecUpdateConfig {
    parallelism: i64?,
    delay: i64?,
    failure_action: ServiceSpecUpdateConfigFailureActionEnum?,
    monitor: i64?,
    max_failure_ratio: f64?,
    order: ServiceSpecUpdateConfigOrderEnum?,
    fn default(): ServiceSpecUpdateConfig;
    fn fieldCount(): usize;
}

export class ServiceUpdateResponse {
    warnings: (&[]&[]u8)?,
    fn default(): ServiceUpdateResponse;
    fn fieldCount(): usize;
}

export class ServiceUpdateStatus {
    state: ServiceUpdateStatusStateEnum?,
    started_at: (&[]u8)?,
    completed_at: (&[]u8)?,
    message: (&[]u8)?,
    fn default(): ServiceUpdateStatus;
    fn fieldCount(): usize;
}

export class SwarmSpecCaConfigExternalCAs {
    protocol: SwarmSpecCaConfigExternalCAsProtocolEnum?,
    url: (&[]u8)?,
    options: (&[]KeyValue)?,
    ca_cert: (&[]u8)?,
    fn default(): SwarmSpecCaConfigExternalCAs;
    fn fieldCount(): usize;
}

export class SwarmSpecDispatcher {
    heartbeat_period: i64?,
    fn default(): SwarmSpecDispatcher;
    fn fieldCount(): usize;
}

export class SwarmSpecEncryptionConfig {
    auto_lock_managers: bool?,
    fn default(): SwarmSpecEncryptionConfig;
    fn fieldCount(): usize;
}

export class SwarmSpecOrchestration {
    task_history_retention_limit: i64?,
    fn default(): SwarmSpecOrchestration;
    fn fieldCount(): usize;
}

export class SwarmSpecRaft {
    snapshot_interval: u64?,
    keep_old_snapshots: u64?,
    log_entries_for_slow_followers: u64?,
    election_tick: i64?,
    heartbeat_tick: i64?,
    fn default(): SwarmSpecRaft;
    fn fieldCount(): usize;
}

export class SwarmSpecTaskDefaultsLogDriver {
    name: (&[]u8)?,
    options: (&[]KeyValue)?,
    fn default(): SwarmSpecTaskDefaultsLogDriver;
    fn fieldCount(): usize;
}

export class SystemAuthResponse {
    status: &[]u8,
    identity_token: (&[]u8)?,
    fn default(): SystemAuthResponse;
    fn fieldCount(): usize;
}

export class SystemEventsResponseActor {
    id: (&[]u8)?,
    attributes: (&[]KeyValue)?,
    fn default(): SystemEventsResponseActor;
    fn fieldCount(): usize;
}

export class SystemInfoDefaultAddressPools {
    base: (&[]u8)?,
    size: i64?,
    fn default(): SystemInfoDefaultAddressPools;
    fn fieldCount(): usize;
}

export class SystemVersionComponents {
    name: &[]u8,
    version: &[]u8,
    details: (&[]KeyValue)?,
    fn default(): SystemVersionComponents;
    fn fieldCount(): usize;
}

export class SystemVersionPlatform {
    name: &[]u8,
    fn default(): SystemVersionPlatform;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecDnsConfig {
    nameservers: (&[]&[]u8)?,
    search: (&[]&[]u8)?,
    options: (&[]&[]u8)?,
    fn default(): TaskSpecContainerSpecDnsConfig;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecFile {
    name: (&[]u8)?,
    uid: (&[]u8)?,
    gid: (&[]u8)?,
    mode: u32?,
    fn default(): TaskSpecContainerSpecFile;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecFile1 {
    name: (&[]u8)?,
    uid: (&[]u8)?,
    gid: (&[]u8)?,
    mode: u32?,
    fn default(): TaskSpecContainerSpecFile1;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecPrivilegesCredentialSpec {
    config: (&[]u8)?,
    file: (&[]u8)?,
    registry: (&[]u8)?,
    fn default(): TaskSpecContainerSpecPrivilegesCredentialSpec;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecPrivilegesSeLinuxContext {
    disable: bool?,
    user: (&[]u8)?,
    role: (&[]u8)?,
    typ: (&[]u8)?,
    level: (&[]u8)?,
    fn default(): TaskSpecContainerSpecPrivilegesSeLinuxContext;
    fn fieldCount(): usize;
}

export class TaskSpecLogDriver {
    name: (&[]u8)?,
    options: (&[]KeyValue)?,
    fn default(): TaskSpecLogDriver;
    fn fieldCount(): usize;
}

export class TaskSpecNetworkAttachmentSpec {
    container_id: (&[]u8)?,
    fn default(): TaskSpecNetworkAttachmentSpec;
    fn fieldCount(): usize;
}

export class TaskSpecPlacementSpread {
    spread_descriptor: (&[]u8)?,
    fn default(): TaskSpecPlacementSpread;
    fn fieldCount(): usize;
}

export class TaskSpecRestartPolicy {
    condition: TaskSpecRestartPolicyConditionEnum?,
    delay: i64?,
    max_attempts: i64?,
    window: i64?,
    fn default(): TaskSpecRestartPolicy;
    fn fieldCount(): usize;
}

export class TaskStatusContainerStatus {
    container_id: (&[]u8)?,
    pid: i64?,
    exit_code: i64?,
    fn default(): TaskStatusContainerStatus;
    fn fieldCount(): usize;
}

export class ThrottleDevice {
    path: (&[]u8)?,
    rate: i64?,
    fn default(): ThrottleDevice;
    fn fieldCount(): usize;
}

export class TlsInfo {
    trust_root: (&[]u8)?,
    cert_issuer_subject: (&[]u8)?,
    cert_issuer_public_key: (&[]u8)?,
    fn default(): TlsInfo;
    fn fieldCount(): usize;
}

export class UnlockKeyResponse {
    unlock_key: (&[]u8)?,
    fn default(): UnlockKeyResponse;
    fn fieldCount(): usize;
}

export class VolumeConfig {
    name: (&[]u8)?,
    driver: (&[]u8)?,
    driver_opts: (&[]KeyValue)?,
    labels: (&[]KeyValue)?,
    fn default(): VolumeConfig;
    fn fieldCount(): usize;
}

export class VolumePruneResponse {
    volumes_deleted: (&[]&[]u8)?,
    space_reclaimed: i64?,
    fn default(): VolumePruneResponse;
    fn fieldCount(): usize;
}

export class VolumeUsageData {
    size: i64,
    ref_count: i64,
    fn default(): VolumeUsageData;
    fn fieldCount(): usize;
}

export class NetworkSettings {
    bridge: (&[]u8)?,
    sandbox_id: (&[]u8)?,
    hairpin_mode: bool?,
    link_local_ipv6_address: (&[]u8)?,
    link_local_ipv6_prefix_len: i64?,
    ports: (&[]u8)?,
    sandbox_key: (&[]u8)?,
    secondary_ip_addresses: (&[]Address)?,
    secondary_ipv6_addresses: (&[]Address)?,
    endpoint_id: (&[]u8)?,
    gateway: (&[]u8)?,
    global_ipv6_address: (&[]u8)?,
    global_ipv6_prefix_len: i64?,
    ip_address: (&[]u8)?,
    ip_prefix_len: i64?,
    ipv6_gateway: (&[]u8)?,
    mac_address: (&[]u8)?,
    networks: (&[]KeyValue)?,
    fn default(): NetworkSettings;
    fn fieldCount(): usize;
}

export class TaskSpecPluginSpec {
    name: (&[]u8)?,
    remote: (&[]u8)?,
    disabled: bool?,
    plugin_privilege: (&[]Body)?,
    fn default(): TaskSpecPluginSpec;
    fn fieldCount(): usize;
}

export class ContainerWaitResponse {
    status_code: i64,
    error_: ContainerWaitResponseError?,
    fn default(): ContainerWaitResponse;
    fn fieldCount(): usize;
}

export class DistributionInspectResponse {
    descriptor: DistributionInspectResponseDescriptor,
    platforms: &[]DistributionInspectResponsePlatforms,
    fn default(): DistributionInspectResponse;
    fn fieldCount(): usize;
}

export class ConfigSpec {
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    data: (&[]u8)?,
    templating: Driver?,
    fn default(): ConfigSpec;
    fn fieldCount(): usize;
}

export class SecretSpec {
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    data: (&[]u8)?,
    driver: Driver?,
    templating: Driver?,
    fn default(): SecretSpec;
    fn fieldCount(): usize;
}

export class EndpointSettings {
    ipam_config: EndpointIpamConfig?,
    links: (&[]&[]u8)?,
    aliases: (&[]&[]u8)?,
    network_id: (&[]u8)?,
    endpoint_id: (&[]u8)?,
    gateway: (&[]u8)?,
    ip_address: (&[]u8)?,
    ip_prefix_len: i64?,
    ipv6_gateway: (&[]u8)?,
    global_ipv6_address: (&[]u8)?,
    global_ipv6_prefix_len: i64?,
    mac_address: (&[]u8)?,
    driver_opts: (&[]KeyValue)?,
    fn default(): EndpointSettings;
    fn fieldCount(): usize;
}

export class EndpointSpec {
    mode: EndpointSpecModeEnum?,
    ports: (&[]EndpointPortConfig)?,
    fn default(): EndpointSpec;
    fn fieldCount(): usize;
}

export class EngineDescription {
    engine_version: (&[]u8)?,
    labels: (&[]KeyValue)?,
    plugins: (&[]EngineDescriptionPlugins)?,
    fn default(): EngineDescription;
    fn fieldCount(): usize;
}

export class InlineResponse400 {
    error_response: ErrorResponse?,
    message: (&[]u8)?,
    fn default(): InlineResponse400;
    fn fieldCount(): usize;
}

export class GenericResourcesInner {
    named_resource_spec: GenericResourcesInnerNamedResourceSpec?,
    discrete_resource_spec: GenericResourcesInnerDiscreteResourceSpec?,
    fn default(): GenericResourcesInner;
    fn fieldCount(): usize;
}

export class ContainerConfig {
    hostname: (&[]u8)?,
    domainname: (&[]u8)?,
    user: (&[]u8)?,
    attach_stdin: bool?,
    attach_stdout: bool?,
    attach_stderr: bool?,
    exposed_ports: (&[]KeyValue)?,
    tty: bool?,
    open_stdin: bool?,
    stdin_once: bool?,
    env: (&[]&[]u8)?,
    cmd: (&[]&[]u8)?,
    healthcheck: HealthConfig?,
    args_escaped: bool?,
    image: (&[]u8)?,
    volumes: (&[]KeyValue)?,
    working_dir: (&[]u8)?,
    entrypoint: (&[]&[]u8)?,
    network_disabled: bool?,
    mac_address: (&[]u8)?,
    on_build: (&[]&[]u8)?,
    labels: (&[]KeyValue)?,
    stop_signal: (&[]u8)?,
    stop_timeout: i64?,
    shell: (&[]&[]u8)?,
    fn default(): ContainerConfig;
    fn fieldCount(): usize;
}

export class Health {
    status: HealthStatusEnum?,
    failing_streak: i64?,
    log: (&[]HealthcheckResult)?,
    fn default(): Health;
    fn fieldCount(): usize;
}

export class ImagePruneResponse {
    images_deleted: (&[]ImageDeleteResponseItem)?,
    space_reclaimed: i64?,
    fn default(): ImagePruneResponse;
    fn fieldCount(): usize;
}

export class Network {
    name: (&[]u8)?,
    id: (&[]u8)?,
    created: (&[]u8)?,
    scope: (&[]u8)?,
    driver: (&[]u8)?,
    enable_ipv6: bool?,
    ipam: Ipam?,
    internal: bool?,
    attachable: bool?,
    ingress: bool?,
    containers: (&[]KeyValue)?,
    options: (&[]KeyValue)?,
    labels: (&[]KeyValue)?,
    fn default(): Network;
    fn fieldCount(): usize;
}

export class NetworkConfig {
    name: &[]u8,
    check_duplicate: bool?,
    driver: (&[]u8)?,
    internal: bool?,
    attachable: bool?,
    ingress: bool?,
    ipam: Ipam?,
    enable_ipv6: bool?,
    options: (&[]KeyValue)?,
    labels: (&[]KeyValue)?,
    fn default(): NetworkConfig;
    fn fieldCount(): usize;
}

export class MountVolumeOptions {
    no_copy: bool?,
    labels: (&[]KeyValue)?,
    driver_config: MountVolumeOptionsDriverConfig?,
    fn default(): MountVolumeOptions;
    fn fieldCount(): usize;
}

export class ServiceJobStatus {
    job_iteration: ObjectVersion?,
    last_execution: (&[]u8)?,
    fn default(): ServiceJobStatus;
    fn fieldCount(): usize;
}

export class PluginConfigLinux {
    capabilities: &[]&[]u8,
    allow_all_devices: bool,
    devices: &[]PluginDevice,
    fn default(): PluginConfigLinux;
    fn fieldCount(): usize;
}

export class PluginConfigInterface {
    types: &[]PluginInterfaceType,
    socket: &[]u8,
    protocol_scheme: PluginConfigInterfaceProtocolSchemeEnum?,
    fn default(): PluginConfigInterface;
    fn fieldCount(): usize;
}

export class PluginSettings {
    mounts: &[]PluginMount,
    env: &[]&[]u8,
    args: &[]&[]u8,
    devices: &[]PluginDevice,
    fn default(): PluginSettings;
    fn fieldCount(): usize;
}

export class ExecInspectResponse {
    can_remove: bool?,
    detach_keys: (&[]u8)?,
    id: (&[]u8)?,
    running: bool?,
    exit_code: i64?,
    process_config: ProcessConfig?,
    open_stdin: bool?,
    open_stderr: bool?,
    open_stdout: bool?,
    container_id: (&[]u8)?,
    pid: i64?,
    fn default(): ExecInspectResponse;
    fn fieldCount(): usize;
}

export class BuildInfo {
    id: (&[]u8)?,
    stream: (&[]u8)?,
    error_: (&[]u8)?,
    error_detail: ErrorDetail?,
    status: (&[]u8)?,
    progress: (&[]u8)?,
    progress_detail: ProgressDetail?,
    aux: ImageId?,
    fn default(): BuildInfo;
    fn fieldCount(): usize;
}

export class CreateImageInfo {
    id: (&[]u8)?,
    error_: (&[]u8)?,
    status: (&[]u8)?,
    progress: (&[]u8)?,
    progress_detail: ProgressDetail?,
    fn default(): CreateImageInfo;
    fn fieldCount(): usize;
}

export class PushImageInfo {
    error_: (&[]u8)?,
    status: (&[]u8)?,
    progress: (&[]u8)?,
    progress_detail: ProgressDetail?,
    fn default(): PushImageInfo;
    fn fieldCount(): usize;
}

export class TaskSpecResources {
    limits: Limit?,
    reservation: ResourceObject?,
    fn default(): TaskSpecResources;
    fn fieldCount(): usize;
}

export class ServiceSpecMode {
    replicated: ServiceSpecModeReplicated?,
    global: (&[]KeyValue)?,
    replicated_job: ServiceSpecModeReplicatedJob?,
    global_job: (&[]KeyValue)?,
    fn default(): ServiceSpecMode;
    fn fieldCount(): usize;
}

export class SwarmSpecCaConfig {
    node_cert_expiry: i64?,
    external_cas: (&[]SwarmSpecCaConfigExternalCAs)?,
    signing_ca_cert: (&[]u8)?,
    signing_ca_key: (&[]u8)?,
    force_rotate: u64?,
    fn default(): SwarmSpecCaConfig;
    fn fieldCount(): usize;
}

export class SwarmSpecTaskDefaults {
    log_driver: SwarmSpecTaskDefaultsLogDriver?,
    fn default(): SwarmSpecTaskDefaults;
    fn fieldCount(): usize;
}

export class SystemEventsResponse {
    typ: (&[]u8)?,
    action: (&[]u8)?,
    actor_: SystemEventsResponseActor?,
    time: i64?,
    time_nano: i64?,
    fn default(): SystemEventsResponse;
    fn fieldCount(): usize;
}

export class SystemVersion {
    platform: SystemVersionPlatform?,
    components: (&[]SystemVersionComponents)?,
    version: (&[]u8)?,
    api_version: (&[]u8)?,
    min_api_version: (&[]u8)?,
    git_commit: (&[]u8)?,
    go_version: (&[]u8)?,
    os: (&[]u8)?,
    arch: (&[]u8)?,
    kernel_version: (&[]u8)?,
    experimental: bool?,
    build_time: (&[]u8)?,
    fn default(): SystemVersion;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecSecrets {
    file: TaskSpecContainerSpecFile?,
    secret_id: (&[]u8)?,
    secret_name: (&[]u8)?,
    fn default(): TaskSpecContainerSpecSecrets;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecConfigs {
    file: TaskSpecContainerSpecFile1?,
    runtime: (&[]KeyValue)?,
    config_id: (&[]u8)?,
    config_name: (&[]u8)?,
    fn default(): TaskSpecContainerSpecConfigs;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpecPrivileges {
    credential_spec: TaskSpecContainerSpecPrivilegesCredentialSpec?,
    se_linux_context: TaskSpecContainerSpecPrivilegesSeLinuxContext?,
    fn default(): TaskSpecContainerSpecPrivileges;
    fn fieldCount(): usize;
}

export class TaskSpecPlacementPreferences {
    spread: TaskSpecPlacementSpread?,
    fn default(): TaskSpecPlacementPreferences;
    fn fieldCount(): usize;
}

export class TaskStatus {
    timestamp: (&[]u8)?,
    state: TaskState?,
    message: (&[]u8)?,
    err: (&[]u8)?,
    container_status: TaskStatusContainerStatus?,
    fn default(): TaskStatus;
    fn fieldCount(): usize;
}

export class Resources {
    cpu_shares: i64?,
    memory: i64?,
    cgroup_parent: (&[]u8)?,
    blkio_weight: u16?,
    blkio_weight_device: (&[]ResourcesBlkioWeightDevice)?,
    blkio_device_read_bps: (&[]ThrottleDevice)?,
    blkio_device_write_bps: (&[]ThrottleDevice)?,
    blkio_device_read_iops: (&[]ThrottleDevice)?,
    blkio_device_write_iops: (&[]ThrottleDevice)?,
    cpu_period: i64?,
    cpu_quota: i64?,
    cpu_realtime_period: i64?,
    cpu_realtime_runtime: i64?,
    cpuset_cpus: (&[]u8)?,
    cpuset_mems: (&[]u8)?,
    devices: (&[]DeviceMapping)?,
    device_cgroup_rules: (&[]&[]u8)?,
    device_requests: (&[]DeviceRequest)?,
    kernel_memory: i64?,
    kernel_memory_tcp: i64?,
    memory_reservation: i64?,
    memory_swap: i64?,
    memory_swappiness: i64?,
    nano_cpus: i64?,
    oom_kill_disable: bool?,
    init_: bool?,
    pids_limit: i64?,
    ulimits: (&[]ResourcesUlimits)?,
    cpu_count: i64?,
    cpu_percent: i64?,
    io_maximum_iops: i64?,
    io_maximum_bandwidth: i64?,
    fn default(): Resources;
    fn fieldCount(): usize;
}

export class Volume {
    name: &[]u8,
    driver: &[]u8,
    mountpoint: &[]u8,
    created_at: (&[]u8)?,
    status: (&[]KeyValue)?,
    labels: &[]KeyValue,
    scope: VolumeScopeEnum?,
    options: &[]KeyValue,
    usage_data: VolumeUsageData?,
    fn default(): Volume;
    fn fieldCount(): usize;
}

export class Config {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: ConfigSpec?,
    fn default(): Config;
    fn fieldCount(): usize;
}

export class Secret {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: SecretSpec?,
    fn default(): Secret;
    fn fieldCount(): usize;
}

export class Container {
    container: (&[]u8)?,
    endpoint_config: EndpointSettings?,
    fn default(): Container;
    fn fieldCount(): usize;
}

export class ServiceEndpoint {
    spec: EndpointSpec?,
    ports: (&[]EndpointPortConfig)?,
    virtual_i_ps: (&[]ServiceEndpointVirtualIPs)?,
    fn default(): ServiceEndpoint;
    fn fieldCount(): usize;
}

export class NodeDescription {
    hostname: (&[]u8)?,
    platform: Platform?,
    resources: ResourceObject?,
    engine: EngineDescription?,
    tls_info: TlsInfo?,
    fn default(): NodeDescription;
    fn fieldCount(): usize;
}

export class Image {
    id: &[]u8,
    repo_tags: (&[]&[]u8)?,
    repo_digests: (&[]&[]u8)?,
    parent: &[]u8,
    comment: &[]u8,
    created: &[]u8,
    container: &[]u8,
    container_config: ContainerConfig?,
    docker_version: &[]u8,
    author: &[]u8,
    config: ContainerConfig?,
    architecture: &[]u8,
    os: &[]u8,
    os_version: (&[]u8)?,
    size: i64,
    virtual_size: i64,
    graph_driver: GraphDriverData,
    root_fs: ImageRootFs,
    metadata: ImageMetadata?,
    fn default(): Image;
    fn fieldCount(): usize;
}

export class ContainerState {
    status: ContainerStateStatusEnum?,
    running: bool?,
    paused: bool?,
    restarting: bool?,
    oom_killed: bool?,
    dead: bool?,
    pid: i64?,
    exit_code: i64?,
    error_: (&[]u8)?,
    started_at: (&[]u8)?,
    finished_at: (&[]u8)?,
    health: Health?,
    fn default(): ContainerState;
    fn fieldCount(): usize;
}

export class Mount {
    target: (&[]u8)?,
    source: (&[]u8)?,
    typ: MountTypeEnum?,
    read_only: bool?,
    consistency: (&[]u8)?,
    bind_options: MountBindOptions?,
    volume_options: MountVolumeOptions?,
    tmpfs_options: MountTmpfsOptions?,
    fn default(): Mount;
    fn fieldCount(): usize;
}

export class PluginConfig {
    docker_version: (&[]u8)?,
    description: &[]u8,
    documentation: &[]u8,
    interface_: PluginConfigInterface,
    entrypoint: &[]&[]u8,
    work_dir: &[]u8,
    user: PluginConfigUser?,
    network: PluginConfigNetwork,
    linux: PluginConfigLinux,
    propagated_mount: &[]u8,
    ipc_host: bool,
    pid_host: bool,
    mounts: &[]PluginMount,
    env: &[]PluginEnv,
    args: PluginConfigArgs,
    rootfs: PluginConfigRootfs?,
    fn default(): PluginConfig;
    fn fieldCount(): usize;
}

export class SwarmSpec {
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    orchestration: SwarmSpecOrchestration?,
    raft: SwarmSpecRaft?,
    dispatcher: SwarmSpecDispatcher?,
    ca_config: SwarmSpecCaConfig?,
    encryption_config: SwarmSpecEncryptionConfig?,
    task_defaults: SwarmSpecTaskDefaults?,
    fn default(): SwarmSpec;
    fn fieldCount(): usize;
}

export class TaskSpecPlacement {
    constraints: (&[]&[]u8)?,
    preferences: (&[]TaskSpecPlacementPreferences)?,
    max_replicas: i64?,
    platforms: (&[]Platform)?,
    fn default(): TaskSpecPlacement;
    fn fieldCount(): usize;
}

export class SystemDataUsageResponse {
    layers_size: i64?,
    images: (&[]ImageSummary)?,
    containers: (&[]&[]u8)?,
    volumes: (&[]Volume)?,
    build_cache: (&[]BuildCache)?,
    fn default(): SystemDataUsageResponse;
    fn fieldCount(): usize;
}

export class VolumeListResponse {
    volumes: &[]Volume,
    warnings: &[]&[]u8,
    fn default(): VolumeListResponse;
    fn fieldCount(): usize;
}

export class Node {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: NodeSpec?,
    description: NodeDescription?,
    status: NodeStatus?,
    manager_status: ManagerStatus?,
    fn default(): Node;
    fn fieldCount(): usize;
}

export class ContainerSummaryInner {
    id: (&[]u8)?,
    names: (&[]&[]u8)?,
    image: (&[]u8)?,
    image_id: (&[]u8)?,
    command: (&[]u8)?,
    created: i64?,
    ports: (&[]Port)?,
    size_rw: i64?,
    size_root_fs: i64?,
    labels: (&[]KeyValue)?,
    state: (&[]u8)?,
    status: (&[]u8)?,
    host_config: ContainerSummaryInnerHostConfig?,
    network_settings: ContainerSummaryInnerNetworkSettings?,
    mounts: (&[]Mount)?,
    fn default(): ContainerSummaryInner;
    fn fieldCount(): usize;
}

export class HostConfig {
    cpu_shares: i64?,
    memory: i64?,
    cgroup_parent: (&[]u8)?,
    blkio_weight: u16?,
    blkio_weight_device: (&[]ResourcesBlkioWeightDevice)?,
    blkio_device_read_bps: (&[]ThrottleDevice)?,
    blkio_device_write_bps: (&[]ThrottleDevice)?,
    blkio_device_read_iops: (&[]ThrottleDevice)?,
    blkio_device_write_iops: (&[]ThrottleDevice)?,
    cpu_period: i64?,
    cpu_quota: i64?,
    cpu_realtime_period: i64?,
    cpu_realtime_runtime: i64?,
    cpuset_cpus: (&[]u8)?,
    cpuset_mems: (&[]u8)?,
    devices: (&[]DeviceMapping)?,
    device_cgroup_rules: (&[]&[]u8)?,
    device_requests: (&[]DeviceRequest)?,
    kernel_memory: i64?,
    kernel_memory_tcp: i64?,
    memory_reservation: i64?,
    memory_swap: i64?,
    memory_swappiness: i64?,
    nano_cpus: i64?,
    oom_kill_disable: bool?,
    init_: bool?,
    pids_limit: i64?,
    ulimits: (&[]ResourcesUlimits)?,
    cpu_count: i64?,
    cpu_percent: i64?,
    io_maximum_iops: i64?,
    io_maximum_bandwidth: i64?,
    binds: (&[]&[]u8)?,
    container_id_file: (&[]u8)?,
    log_config: HostConfigLogConfig?,
    network_mode: (&[]u8)?,
    port_bindings: (&[]u8)?,
    restart_policy: RestartPolicy?,
    auto_remove: bool?,
    volume_driver: (&[]u8)?,
    volumes_from: (&[]&[]u8)?,
    mounts: (&[]Mount)?,
    cap_add: (&[]&[]u8)?,
    cap_drop: (&[]&[]u8)?,
    cgroupns_mode: HostConfigCgroupnsModeEnum?,
    dns: (&[]&[]u8)?,
    dns_options: (&[]&[]u8)?,
    dns_search: (&[]&[]u8)?,
    extra_hosts: (&[]&[]u8)?,
    group_add: (&[]&[]u8)?,
    ipc_mode: (&[]u8)?,
    cgroup: (&[]u8)?,
    links: (&[]&[]u8)?,
    oom_score_adj: i64?,
    pid_mode: (&[]u8)?,
    privileged: bool?,
    publish_all_ports: bool?,
    readonly_rootfs: bool?,
    security_opt: (&[]&[]u8)?,
    storage_opt: (&[]KeyValue)?,
    tmpfs: (&[]KeyValue)?,
    uts_mode: (&[]u8)?,
    userns_mode: (&[]u8)?,
    shm_size: usize?,
    sysctls: (&[]KeyValue)?,
    runtime: (&[]u8)?,
    console_size: (&[]i32)?,
    isolation: HostConfigIsolationEnum?,
    masked_paths: (&[]&[]u8)?,
    readonly_paths: (&[]&[]u8)?,
    fn default(): HostConfig;
    fn fieldCount(): usize;
}

export class TaskSpecContainerSpec {
    image: (&[]u8)?,
    labels: (&[]KeyValue)?,
    command: (&[]&[]u8)?,
    args: (&[]&[]u8)?,
    hostname: (&[]u8)?,
    env: (&[]&[]u8)?,
    dir: (&[]u8)?,
    user: (&[]u8)?,
    groups: (&[]&[]u8)?,
    privileges: TaskSpecContainerSpecPrivileges?,
    tty: bool?,
    open_stdin: bool?,
    read_only: bool?,
    mounts: (&[]Mount)?,
    stop_signal: (&[]u8)?,
    stop_grace_period: i64?,
    health_check: HealthConfig?,
    hosts: (&[]&[]u8)?,
    dns_config: TaskSpecContainerSpecDnsConfig?,
    secrets: (&[]TaskSpecContainerSpecSecrets)?,
    configs: (&[]TaskSpecContainerSpecConfigs)?,
    isolation: TaskSpecContainerSpecIsolationEnum?,
    init_: bool?,
    sysctls: (&[]KeyValue)?,
    capability_add: (&[]&[]u8)?,
    capability_drop: (&[]&[]u8)?,
    ulimits: (&[]ResourcesUlimits)?,
    fn default(): TaskSpecContainerSpec;
    fn fieldCount(): usize;
}

export class Plugin {
    id: (&[]u8)?,
    name: &[]u8,
    enabled: bool,
    settings: PluginSettings,
    plugin_reference: (&[]u8)?,
    config: PluginConfig,
    fn default(): Plugin;
    fn fieldCount(): usize;
}

export class Body1 {
    listen_addr: (&[]u8)?,
    advertise_addr: (&[]u8)?,
    data_path_addr: (&[]u8)?,
    data_path_port: u32?,
    default_addr_pool: (&[]&[]u8)?,
    force_new_cluster: bool?,
    subnet_size: u32?,
    spec: SwarmSpec?,
    fn default(): Body1;
    fn fieldCount(): usize;
}

export class ClusterInfo {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: SwarmSpec?,
    tls_info: TlsInfo?,
    root_rotation_in_progress: bool?,
    data_path_port: u32?,
    default_addr_pool: (&[]&[]u8)?,
    subnet_size: u32?,
    fn default(): ClusterInfo;
    fn fieldCount(): usize;
}

export class Swarm {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: SwarmSpec?,
    tls_info: TlsInfo?,
    root_rotation_in_progress: bool?,
    data_path_port: u32?,
    default_addr_pool: (&[]&[]u8)?,
    subnet_size: u32?,
    join_tokens: JoinTokens?,
    fn default(): Swarm;
    fn fieldCount(): usize;
}

export class ContainerInspectResponse {
    id: (&[]u8)?,
    created: (&[]u8)?,
    path: (&[]u8)?,
    args: (&[]&[]u8)?,
    state: ContainerState?,
    image: (&[]u8)?,
    resolv_conf_path: (&[]u8)?,
    hostname_path: (&[]u8)?,
    hosts_path: (&[]u8)?,
    log_path: (&[]u8)?,
    name: (&[]u8)?,
    restart_count: i64?,
    driver: (&[]u8)?,
    platform: (&[]u8)?,
    mount_label: (&[]u8)?,
    process_label: (&[]u8)?,
    app_armor_profile: (&[]u8)?,
    exec_ids: (&[]&[]u8)?,
    host_config: HostConfig?,
    graph_driver: GraphDriverData?,
    size_rw: i64?,
    size_root_fs: i64?,
    mounts: (&[]MountPoint)?,
    config: ContainerConfig?,
    network_settings: NetworkSettings?,
    fn default(): ContainerInspectResponse;
    fn fieldCount(): usize;
}

export class TaskSpec {
    plugin_spec: TaskSpecPluginSpec?,
    container_spec: TaskSpecContainerSpec?,
    network_attachment_spec: TaskSpecNetworkAttachmentSpec?,
    resources: TaskSpecResources?,
    restart_policy: TaskSpecRestartPolicy?,
    placement: TaskSpecPlacement?,
    force_update: i64?,
    runtime: (&[]u8)?,
    networks: (&[]NetworkAttachmentConfig)?,
    log_driver: TaskSpecLogDriver?,
    fn default(): TaskSpec;
    fn fieldCount(): usize;
}

export class SwarmInfo {
    node_id: (&[]u8)?,
    node_addr: (&[]u8)?,
    local_node_state: LocalNodeState?,
    control_available: bool?,
    error_: (&[]u8)?,
    remote_managers: (&[]PeerNode)?,
    nodes: i64?,
    managers: i64?,
    cluster: ClusterInfo?,
    fn default(): SwarmInfo;
    fn fieldCount(): usize;
}

export class ServiceSpec {
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    task_template: TaskSpec?,
    mode: ServiceSpecMode?,
    update_config: ServiceSpecUpdateConfig?,
    rollback_config: ServiceSpecRollbackConfig?,
    networks: (&[]NetworkAttachmentConfig)?,
    endpoint_spec: EndpointSpec?,
    fn default(): ServiceSpec;
    fn fieldCount(): usize;
}

export class Task {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    name: (&[]u8)?,
    labels: (&[]KeyValue)?,
    spec: TaskSpec?,
    service_id: (&[]u8)?,
    slot: i64?,
    node_id: (&[]u8)?,
    assigned_generic_resources: (&[]u8)?,
    status: TaskStatus?,
    desired_state: TaskState?,
    job_iteration: ObjectVersion?,
    fn default(): Task;
    fn fieldCount(): usize;
}

export class SystemInfo {
    id: (&[]u8)?,
    containers: i64?,
    containers_running: i64?,
    containers_paused: i64?,
    containers_stopped: i64?,
    images: i64?,
    driver: (&[]u8)?,
    driver_status: (&[]&[]&[]u8)?,
    docker_root_dir: (&[]u8)?,
    plugins: PluginsInfo?,
    memory_limit: bool?,
    swap_limit: bool?,
    kernel_memory: bool?,
    cpu_cfs_period: bool?,
    cpu_cfs_quota: bool?,
    cpu_shares: bool?,
    cpu_set: bool?,
    pids_limit: bool?,
    oom_kill_disable: bool?,
    ipv4_forwarding: bool?,
    bridge_nf_iptables: bool?,
    bridge_nf_ip6tables: bool?,
    debug: bool?,
    n_fd: i64?,
    n_goroutines: i64?,
    system_time: (&[]u8)?,
    logging_driver: (&[]u8)?,
    cgroup_driver: SystemInfoCgroupDriverEnum?,
    cgroup_version: SystemInfoCgroupVersionEnum?,
    n_events_listener: i64?,
    kernel_version: (&[]u8)?,
    operating_system: (&[]u8)?,
    os_version: (&[]u8)?,
    os_type: (&[]u8)?,
    architecture: (&[]u8)?,
    ncpu: i64?,
    mem_total: i64?,
    index_server_address: (&[]u8)?,
    registry_config: RegistryServiceConfig?,
    generic_resources: (&[]u8)?,
    http_proxy: (&[]u8)?,
    https_proxy: (&[]u8)?,
    no_proxy: (&[]u8)?,
    name: (&[]u8)?,
    labels: (&[]&[]u8)?,
    experimental_build: bool?,
    server_version: (&[]u8)?,
    cluster_store: (&[]u8)?,
    cluster_advertise: (&[]u8)?,
    runtimes: (&[]KeyValue)?,
    default_runtime: (&[]u8)?,
    swarm: SwarmInfo?,
    live_restore_enabled: bool?,
    isolation: SystemInfoIsolationEnum?,
    init_binary: (&[]u8)?,
    containerd_commit: Commit?,
    runc_commit: Commit?,
    init_commit: Commit?,
    security_options: (&[]&[]u8)?,
    product_license: (&[]u8)?,
    default_address_pools: (&[]SystemInfoDefaultAddressPools)?,
    warnings: (&[]&[]u8)?,
    fn default(): SystemInfo;
    fn fieldCount(): usize;
}

export class Service {
    id: (&[]u8)?,
    version: ObjectVersion?,
    created_at: (&[]u8)?,
    updated_at: (&[]u8)?,
    spec: ServiceSpec?,
    endpoint: ServiceEndpoint?,
    update_status: ServiceUpdateStatus?,
    service_status: ServiceServiceStatus?,
    job_status: ServiceJobStatus?,
    fn default(): Service;
    fn fieldCount(): usize;
}

