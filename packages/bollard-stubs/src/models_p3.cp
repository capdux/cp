// Docker Engine API v1.41 models — part 3 of 5
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");
import { KeyValue, FieldDescriptor } from "./common.cp";
import { RestartPolicyNameEnum, ServiceSpecRollbackConfigFailureActionEnum, ServiceSpecRollbackConfigOrderEnum, ServiceSpecUpdateConfigFailureActionEnum, ServiceSpecUpdateConfigOrderEnum, ServiceUpdateStatusStateEnum, SwarmSpecCaConfigExternalCAsProtocolEnum, TaskSpecRestartPolicyConditionEnum } from "./enums.cp";

pub struct ProcessConfig {
    pub privileged: bool?;
    pub user: ([]const u8)?;
    pub tty: bool?;
    pub entrypoint: ([]const u8)?;
    pub arguments: ([]const []const u8)?;

    pub static fn default(): ProcessConfig {
        return ProcessConfig{
            .privileged = null,
            .user = null,
            .tty = null,
            .entrypoint = null,
            .arguments = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct ProgressDetail {
    pub current: i64?;
    pub total: i64?;

    pub static fn default(): ProgressDetail {
        return ProgressDetail{
            .current = null,
            .total = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// RegistryServiceConfig stores daemon registry services configuration.
pub struct RegistryServiceConfig {
    /// List of IP ranges to which nondistributable artifacts can be pushed, using the CIDR syntax [RFC 4632](https://tools.ietf.org/html/4632).  Some images (for example, Windows base images) contain artifacts whose distribution is restricted by license. When these images are pushed to a registry, restricted artifacts are not included.  This configuration override this behavior, and enables the daemon to push nondistributable artifacts to all registries whose resolved IP address is within the subnet described by the CIDR syntax.  This option is useful when pushing images containing nondistributable artifacts to a registry on an air-gapped network so hosts on that network can pull the images without connecting to another server.  > **Warning**: Nondistributable artifacts typically have restrictions > on how and where they can be distributed and shared. Only use this > feature to push artifacts to private registries and ensure that you > are in compliance with any terms that cover redistributing > nondistributable artifacts.
    pub allow_nondistributable_artifacts_cid_rs: ([]const []const u8)?;
    /// List of registry hostnames to which nondistributable artifacts can be pushed, using the format `<hostname>[:<port>]` or `<IP address>[:<port>]`.  Some images (for example, Windows base images) contain artifacts whose distribution is restricted by license. When these images are pushed to a registry, restricted artifacts are not included.  This configuration override this behavior for the specified registries.  This option is useful when pushing images containing nondistributable artifacts to a registry on an air-gapped network so hosts on that network can pull the images without connecting to another server.  > **Warning**: Nondistributable artifacts typically have restrictions > on how and where they can be distributed and shared. Only use this > feature to push artifacts to private registries and ensure that you > are in compliance with any terms that cover redistributing > nondistributable artifacts.
    pub allow_nondistributable_artifacts_hostnames: ([]const []const u8)?;
    /// List of IP ranges of insecure registries, using the CIDR syntax ([RFC 4632](https://tools.ietf.org/html/4632)). Insecure registries accept un-encrypted (HTTP) and/or untrusted (HTTPS with certificates from unknown CAs) communication.  By default, local registries (`127.0.0.0/8`) are configured as insecure. All other registries are secure. Communicating with an insecure registry is not possible if the daemon assumes that registry is secure.  This configuration override this behavior, insecure communication with registries whose resolved IP address is within the subnet described by the CIDR syntax.  Registries can also be marked insecure by hostname. Those registries are listed under `IndexConfigs` and have their `Secure` field set to `false`.  > **Warning**: Using this option can be useful when running a local > registry, but introduces security vulnerabilities. This option > should therefore ONLY be used for testing purposes. For increased > security, users should add their CA to their system's list of trusted > CAs instead of enabling this option.
    pub insecure_registry_cid_rs: ([]const []const u8)?;
    pub index_configs: ([]const KeyValue)?;
    /// List of registry URLs that act as a mirror for the official (`docker.io`) registry.
    pub mirrors: ([]const []const u8)?;

    pub static fn default(): RegistryServiceConfig {
        return RegistryServiceConfig{
            .allow_nondistributable_artifacts_cid_rs = null,
            .allow_nondistributable_artifacts_hostnames = null,
            .insecure_registry_cid_rs = null,
            .index_configs = null,
            .mirrors = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// An object describing the resources which can be advertised by a node and requested by a task.
pub struct ResourceObject {
    pub nano_cp_us: i64?;
    pub memory_bytes: i64?;
    pub generic_resources: ([]const u8)?;

    pub static fn default(): ResourceObject {
        return ResourceObject{
            .nano_cp_us = null,
            .memory_bytes = null,
            .generic_resources = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct ResourcesBlkioWeightDevice {
    pub path: ([]const u8)?;
    pub weight: usize?;

    pub static fn default(): ResourcesBlkioWeightDevice {
        return ResourcesBlkioWeightDevice{
            .path = null,
            .weight = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ResourcesUlimits {
    /// Name of ulimit
    pub name: ([]const u8)?;
    /// Soft limit
    pub soft: i64?;
    /// Hard limit
    pub hard: i64?;

    pub static fn default(): ResourcesUlimits {
        return ResourcesUlimits{
            .name = null,
            .soft = null,
            .hard = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// The behavior to apply when the container exits. The default is not to restart.  An ever increasing delay (double the previous delay, starting at 100ms) is added before each restart to prevent flooding the server.
pub struct RestartPolicy {
    /// - Empty string means not to restart - `always` Always restart - `unless-stopped` Restart always except when the user has manually stopped the container - `on-failure` Restart only when the container exit code is non-zero
    pub name: RestartPolicyNameEnum?;
    /// If `on-failure` is used, the number of times to retry before giving up.
    pub maximum_retry_count: i64?;

    pub static fn default(): RestartPolicy {
        return RestartPolicy{
            .name = null,
            .maximum_retry_count = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Runtime describes an [OCI compliant](https://github.com/opencontainers/runtime-spec) runtime.  The runtime is invoked by the daemon via the `containerd` daemon. OCI runtimes act as an interface to the Linux kernel namespaces, cgroups, and SELinux.
pub struct Runtime {
    /// Name and, optional, path, of the OCI executable binary.  If the path is omitted, the daemon searches the host's `$PATH` for the binary and uses the first result.
    pub path: ([]const u8)?;
    /// List of command-line arguments to pass to the runtime when invoked.
    pub runtime_args: ([]const []const u8)?;

    pub static fn default(): Runtime {
        return Runtime{
            .path = null,
            .runtime_args = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ServiceCreateResponse {
    /// The ID of the created service.
    pub id: ([]const u8)?;
    /// Optional warning message
    pub warning: ([]const u8)?;

    pub static fn default(): ServiceCreateResponse {
        return ServiceCreateResponse{
            .id = null,
            .warning = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ServiceEndpointVirtualIPs {
    pub network_id: ([]const u8)?;
    pub addr: ([]const u8)?;

    pub static fn default(): ServiceEndpointVirtualIPs {
        return ServiceEndpointVirtualIPs{
            .network_id = null,
            .addr = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// The status of the service's tasks. Provided only when requested as part of a ServiceList operation.
pub struct ServiceServiceStatus {
    /// The number of tasks for the service currently in the Running state.
    pub running_tasks: u64?;
    /// The number of tasks for the service desired to be running. For replicated services, this is the replica count from the service spec. For global services, this is computed by taking count of all tasks for the service with a Desired State other than Shutdown.
    pub desired_tasks: u64?;
    /// The number of tasks for a job that are in the Completed state. This field must be cross-referenced with the service type, as the value of 0 may mean the service is not in a job mode, or it may mean the job-mode service has no tasks yet Completed.
    pub completed_tasks: u64?;

    pub static fn default(): ServiceServiceStatus {
        return ServiceServiceStatus{
            .running_tasks = null,
            .desired_tasks = null,
            .completed_tasks = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct ServiceSpecModeReplicated {
    pub replicas: i64?;

    pub static fn default(): ServiceSpecModeReplicated {
        return ServiceSpecModeReplicated{
            .replicas = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// The mode used for services with a finite number of tasks that run to a completed state.
pub struct ServiceSpecModeReplicatedJob {
    /// The maximum number of replicas to run simultaneously.
    pub max_concurrent: i64?;
    /// The total number of replicas desired to reach the Completed state. If unset, will default to the value of `MaxConcurrent`
    pub total_completions: i64?;

    pub static fn default(): ServiceSpecModeReplicatedJob {
        return ServiceSpecModeReplicatedJob{
            .max_concurrent = null,
            .total_completions = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Specification for the rollback strategy of the service.
pub struct ServiceSpecRollbackConfig {
    /// Maximum number of tasks to be rolled back in one iteration (0 means unlimited parallelism).
    pub parallelism: i64?;
    /// Amount of time between rollback iterations, in nanoseconds.
    pub delay: i64?;
    /// Action to take if an rolled back task fails to run, or stops running during the rollback.
    pub failure_action: ServiceSpecRollbackConfigFailureActionEnum?;
    /// Amount of time to monitor each rolled back task for failures, in nanoseconds.
    pub monitor: i64?;
    /// The fraction of tasks that may fail during a rollback before the failure action is invoked, specified as a floating point number between 0 and 1.
    pub max_failure_ratio: f64?;
    /// The order of operations when rolling back a task. Either the old task is shut down before the new task is started, or the new task is started before the old task is shut down.
    pub order: ServiceSpecRollbackConfigOrderEnum?;

    pub static fn default(): ServiceSpecRollbackConfig {
        return ServiceSpecRollbackConfig{
            .parallelism = null,
            .delay = null,
            .failure_action = null,
            .monitor = null,
            .max_failure_ratio = null,
            .order = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 6;
    }
}

/// Specification for the update strategy of the service.
pub struct ServiceSpecUpdateConfig {
    /// Maximum number of tasks to be updated in one iteration (0 means unlimited parallelism).
    pub parallelism: i64?;
    /// Amount of time between updates, in nanoseconds.
    pub delay: i64?;
    /// Action to take if an updated task fails to run, or stops running during the update.
    pub failure_action: ServiceSpecUpdateConfigFailureActionEnum?;
    /// Amount of time to monitor each updated task for failures, in nanoseconds.
    pub monitor: i64?;
    /// The fraction of tasks that may fail during an update before the failure action is invoked, specified as a floating point number between 0 and 1.
    pub max_failure_ratio: f64?;
    /// The order of operations when rolling out an updated task. Either the old task is shut down before the new task is started, or the new task is started before the old task is shut down.
    pub order: ServiceSpecUpdateConfigOrderEnum?;

    pub static fn default(): ServiceSpecUpdateConfig {
        return ServiceSpecUpdateConfig{
            .parallelism = null,
            .delay = null,
            .failure_action = null,
            .monitor = null,
            .max_failure_ratio = null,
            .order = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 6;
    }
}

pub struct ServiceUpdateResponse {
    /// Optional warning messages
    pub warnings: ([]const []const u8)?;

    pub static fn default(): ServiceUpdateResponse {
        return ServiceUpdateResponse{
            .warnings = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// The status of a service update.
pub struct ServiceUpdateStatus {
    pub state: ServiceUpdateStatusStateEnum?;
    pub started_at: ([]const u8)?;
    pub completed_at: ([]const u8)?;
    pub message: ([]const u8)?;

    pub static fn default(): ServiceUpdateStatus {
        return ServiceUpdateStatus{
            .state = null,
            .started_at = null,
            .completed_at = null,
            .message = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct SwarmSpecCaConfigExternalCAs {
    /// Protocol for communication with the external CA (currently only `cfssl` is supported).
    pub protocol: SwarmSpecCaConfigExternalCAsProtocolEnum?;
    /// URL where certificate signing requests should be sent.
    pub url: ([]const u8)?;
    /// An object with key/value pairs that are interpreted as protocol-specific options for the external CA driver.
    pub options: ([]const KeyValue)?;
    /// The root CA certificate (in PEM format) this external CA uses to issue TLS certificates (assumed to be to the current swarm root CA certificate if not provided).
    pub ca_cert: ([]const u8)?;

    pub static fn default(): SwarmSpecCaConfigExternalCAs {
        return SwarmSpecCaConfigExternalCAs{
            .protocol = null,
            .url = null,
            .options = null,
            .ca_cert = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// Dispatcher configuration.
pub struct SwarmSpecDispatcher {
    /// The delay for an agent to send a heartbeat to the dispatcher.
    pub heartbeat_period: i64?;

    pub static fn default(): SwarmSpecDispatcher {
        return SwarmSpecDispatcher{
            .heartbeat_period = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Parameters related to encryption-at-rest.
pub struct SwarmSpecEncryptionConfig {
    /// If set, generate a key and use it to lock data stored on the managers.
    pub auto_lock_managers: bool?;

    pub static fn default(): SwarmSpecEncryptionConfig {
        return SwarmSpecEncryptionConfig{
            .auto_lock_managers = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Orchestration configuration.
pub struct SwarmSpecOrchestration {
    /// The number of historic tasks to keep per instance or node. If negative, never remove completed or failed tasks.
    pub task_history_retention_limit: i64?;

    pub static fn default(): SwarmSpecOrchestration {
        return SwarmSpecOrchestration{
            .task_history_retention_limit = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Raft configuration.
pub struct SwarmSpecRaft {
    /// The number of log entries between snapshots.
    pub snapshot_interval: u64?;
    /// The number of snapshots to keep beyond the current snapshot.
    pub keep_old_snapshots: u64?;
    /// The number of log entries to keep around to sync up slow followers after a snapshot is created.
    pub log_entries_for_slow_followers: u64?;
    /// The number of ticks that a follower will wait for a message from the leader before becoming a candidate and starting an election. `ElectionTick` must be greater than `HeartbeatTick`.  A tick currently defaults to one second, so these translate directly to seconds currently, but this is NOT guaranteed.
    pub election_tick: i64?;
    /// The number of ticks between heartbeats. Every HeartbeatTick ticks, the leader will send a heartbeat to the followers.  A tick currently defaults to one second, so these translate directly to seconds currently, but this is NOT guaranteed.
    pub heartbeat_tick: i64?;

    pub static fn default(): SwarmSpecRaft {
        return SwarmSpecRaft{
            .snapshot_interval = null,
            .keep_old_snapshots = null,
            .log_entries_for_slow_followers = null,
            .election_tick = null,
            .heartbeat_tick = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// The log driver to use for tasks created in the orchestrator if unspecified by a service.  Updating this value only affects new tasks. Existing tasks continue to use their previously configured log driver until recreated.
pub struct SwarmSpecTaskDefaultsLogDriver {
    /// The log driver to use as a default for new tasks.
    pub name: ([]const u8)?;
    /// Driver-specific options for the selectd log driver, specified as key/value pairs.
    pub options: ([]const KeyValue)?;

    pub static fn default(): SwarmSpecTaskDefaultsLogDriver {
        return SwarmSpecTaskDefaultsLogDriver{
            .name = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct SystemAuthResponse {
    /// The status of the authentication
    pub status: []const u8;
    /// An opaque token used to authenticate a user after a successful login
    pub identity_token: ([]const u8)?;

    pub static fn default(): SystemAuthResponse {
        return SystemAuthResponse{
            .status = "",
            .identity_token = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct SystemEventsResponseActor {
    /// The ID of the object emitting the event
    pub id: ([]const u8)?;
    /// Various key/value attributes of the object, depending on its type
    pub attributes: ([]const KeyValue)?;

    pub static fn default(): SystemEventsResponseActor {
        return SystemEventsResponseActor{
            .id = null,
            .attributes = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct SystemInfoDefaultAddressPools {
    /// The network address in CIDR format
    pub base: ([]const u8)?;
    /// The network pool size
    pub size: i64?;

    pub static fn default(): SystemInfoDefaultAddressPools {
        return SystemInfoDefaultAddressPools{
            .base = null,
            .size = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct SystemVersionComponents {
    /// Name of the component
    pub name: []const u8;
    /// Version of the component
    pub version: []const u8;
    /// Key/value pairs of strings with additional information about the component. These values are intended for informational purposes only, and their content is not defined, and not part of the API specification.  These messages can be printed by the client as information to the user.
    pub details: ([]const KeyValue)?;

    pub static fn default(): SystemVersionComponents {
        return SystemVersionComponents{
            .name = "",
            .version = "",
            .details = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct SystemVersionPlatform {
    pub name: []const u8;

    pub static fn default(): SystemVersionPlatform {
        return SystemVersionPlatform{
            .name = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Specification for DNS related configurations in resolver configuration file (`resolv.conf`).
pub struct TaskSpecContainerSpecDnsConfig {
    /// The IP addresses of the name servers.
    pub nameservers: ([]const []const u8)?;
    /// A search list for host-name lookup.
    pub search: ([]const []const u8)?;
    /// A list of internal resolver variables to be modified (e.g., `debug`, `ndots:3`, etc.).
    pub options: ([]const []const u8)?;

    pub static fn default(): TaskSpecContainerSpecDnsConfig {
        return TaskSpecContainerSpecDnsConfig{
            .nameservers = null,
            .search = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// File represents a specific target that is backed by a file.
pub struct TaskSpecContainerSpecFile {
    /// Name represents the final filename in the filesystem.
    pub name: ([]const u8)?;
    /// UID represents the file UID.
    pub uid: ([]const u8)?;
    /// GID represents the file GID.
    pub gid: ([]const u8)?;
    /// Mode represents the FileMode of the file.
    pub mode: u32?;

    pub static fn default(): TaskSpecContainerSpecFile {
        return TaskSpecContainerSpecFile{
            .name = null,
            .uid = null,
            .gid = null,
            .mode = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// File represents a specific target that is backed by a file.  <p><br /><p>  > **Note**: `Configs.File` and `Configs.Runtime` are mutually exclusive
pub struct TaskSpecContainerSpecFile1 {
    /// Name represents the final filename in the filesystem.
    pub name: ([]const u8)?;
    /// UID represents the file UID.
    pub uid: ([]const u8)?;
    /// GID represents the file GID.
    pub gid: ([]const u8)?;
    /// Mode represents the FileMode of the file.
    pub mode: u32?;

    pub static fn default(): TaskSpecContainerSpecFile1 {
        return TaskSpecContainerSpecFile1{
            .name = null,
            .uid = null,
            .gid = null,
            .mode = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// CredentialSpec for managed service account (Windows only)
pub struct TaskSpecContainerSpecPrivilegesCredentialSpec {
    /// Load credential spec from a Swarm Config with the given ID. The specified config must also be present in the Configs field with the Runtime property set.  <p><br /></p>   > **Note**: `CredentialSpec.File`, `CredentialSpec.Registry`, > and `CredentialSpec.Config` are mutually exclusive.
    pub config: ([]const u8)?;
    /// Load credential spec from this file. The file is read by the daemon, and must be present in the `CredentialSpecs` subdirectory in the docker data directory, which defaults to `C:\\ProgramData\\Docker\\` on Windows.  For example, specifying `spec.json` loads `C:\\ProgramData\\Docker\\CredentialSpecs\\spec.json`.  <p><br /></p>  > **Note**: `CredentialSpec.File`, `CredentialSpec.Registry`, > and `CredentialSpec.Config` are mutually exclusive.
    pub file: ([]const u8)?;
    /// Load credential spec from this value in the Windows registry. The specified registry value must be located in:  `HKLM\\SOFTWARE\\Microsoft\\Windows NT\\CurrentVersion\\Virtualization\\Containers\\CredentialSpecs`  <p><br /></p>   > **Note**: `CredentialSpec.File`, `CredentialSpec.Registry`, > and `CredentialSpec.Config` are mutually exclusive.
    pub registry: ([]const u8)?;

    pub static fn default(): TaskSpecContainerSpecPrivilegesCredentialSpec {
        return TaskSpecContainerSpecPrivilegesCredentialSpec{
            .config = null,
            .file = null,
            .registry = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// SELinux labels of the container
pub struct TaskSpecContainerSpecPrivilegesSeLinuxContext {
    /// Disable SELinux
    pub disable: bool?;
    /// SELinux user label
    pub user: ([]const u8)?;
    /// SELinux role label
    pub role: ([]const u8)?;
    /// SELinux type label
    pub typ: ([]const u8)?;
    /// SELinux level label
    pub level: ([]const u8)?;

    pub static fn default(): TaskSpecContainerSpecPrivilegesSeLinuxContext {
        return TaskSpecContainerSpecPrivilegesSeLinuxContext{
            .disable = null,
            .user = null,
            .role = null,
            .typ = null,
            .level = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// Specifies the log driver to use for tasks created from this spec. If not present, the default one for the swarm will be used, finally falling back to the engine default if not specified.
pub struct TaskSpecLogDriver {
    pub name: ([]const u8)?;
    pub options: ([]const KeyValue)?;

    pub static fn default(): TaskSpecLogDriver {
        return TaskSpecLogDriver{
            .name = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Read-only spec type for non-swarm containers attached to swarm overlay networks.  <p><br /></p>  > **Note**: ContainerSpec, NetworkAttachmentSpec, and PluginSpec are > mutually exclusive. PluginSpec is only used when the Runtime field > is set to `plugin`. NetworkAttachmentSpec is used when the Runtime > field is set to `attachment`.
pub struct TaskSpecNetworkAttachmentSpec {
    /// ID of the container represented by this task
    pub container_id: ([]const u8)?;

    pub static fn default(): TaskSpecNetworkAttachmentSpec {
        return TaskSpecNetworkAttachmentSpec{
            .container_id = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct TaskSpecPlacementSpread {
    /// label descriptor, such as `engine.labels.az`.
    pub spread_descriptor: ([]const u8)?;

    pub static fn default(): TaskSpecPlacementSpread {
        return TaskSpecPlacementSpread{
            .spread_descriptor = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Specification for the restart policy which applies to containers created as part of this service.
pub struct TaskSpecRestartPolicy {
    /// Condition for restart.
    pub condition: TaskSpecRestartPolicyConditionEnum?;
    /// Delay between restart attempts.
    pub delay: i64?;
    /// Maximum attempts to restart a given container before giving up (default value is 0, which is ignored).
    pub max_attempts: i64?;
    /// Windows is the time window used to evaluate the restart policy (default value is 0, which is unbounded).
    pub window: i64?;

    pub static fn default(): TaskSpecRestartPolicy {
        return TaskSpecRestartPolicy{
            .condition = null,
            .delay = null,
            .max_attempts = null,
            .window = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

