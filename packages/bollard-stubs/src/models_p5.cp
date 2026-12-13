// Docker Engine API v1.41 models — part 5 of 5
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");
import { KeyValue, FieldDescriptor } from "./common.cp";
import { ContainerStateStatusEnum, HostConfigCgroupnsModeEnum, HostConfigIsolationEnum, LocalNodeState, MountTypeEnum, SystemInfoCgroupDriverEnum, SystemInfoCgroupVersionEnum, SystemInfoIsolationEnum, TaskSpecContainerSpecIsolationEnum, TaskState, VolumeScopeEnum } from "./enums.cp";
import { BuildCache, Commit, ContainerSummaryInnerHostConfig, ContainerSummaryInnerNetworkSettings, DeviceMapping, DeviceRequest, EndpointPortConfig, GraphDriverData, HealthConfig, HostConfigLogConfig } from "./models_p1.cp";
import { ImageMetadata, ImageRootFs, ImageSummary, JoinTokens, ManagerStatus, MountBindOptions, MountPoint, MountTmpfsOptions, NetworkAttachmentConfig, NodeSpec, NodeStatus, ObjectVersion, PeerNode, Platform, PluginConfigArgs, PluginConfigNetwork, PluginConfigRootfs, PluginConfigUser, PluginEnv, PluginMount, PluginsInfo, Port } from "./models_p2.cp";
import { RegistryServiceConfig, ResourceObject, ResourcesBlkioWeightDevice, ResourcesUlimits, RestartPolicy, ServiceEndpointVirtualIPs, ServiceServiceStatus, ServiceSpecRollbackConfig, ServiceSpecUpdateConfig, ServiceUpdateStatus, SwarmSpecDispatcher, SwarmSpecEncryptionConfig, SwarmSpecOrchestration, SwarmSpecRaft, SystemInfoDefaultAddressPools, SystemVersionComponents, SystemVersionPlatform, TaskSpecContainerSpecDnsConfig, TaskSpecContainerSpecFile, TaskSpecContainerSpecFile1, TaskSpecContainerSpecPrivilegesCredentialSpec, TaskSpecContainerSpecPrivilegesSeLinuxContext, TaskSpecLogDriver, TaskSpecNetworkAttachmentSpec, TaskSpecPlacementSpread, TaskSpecRestartPolicy } from "./models_p3.cp";
import { ConfigSpec, ContainerConfig, EndpointSettings, EndpointSpec, EngineDescription, Health, MountVolumeOptions, NetworkSettings, PluginConfigInterface, PluginConfigLinux, PluginSettings, SecretSpec, ServiceJobStatus, ServiceSpecMode, SwarmSpecCaConfig, SwarmSpecTaskDefaults, TaskSpecPluginSpec, TaskSpecResources, TaskStatusContainerStatus, ThrottleDevice, TlsInfo, VolumeUsageData } from "./models_p4.cp";

/// Response of Engine API: GET \"/version\"
pub struct SystemVersion {
    pub platform: SystemVersionPlatform?;
    /// Information about system components
    pub components: ([]const SystemVersionComponents)?;
    /// The version of the daemon
    pub version: ([]const u8)?;
    /// The default (and highest) API version that is supported by the daemon
    pub api_version: ([]const u8)?;
    /// The minimum API version that is supported by the daemon
    pub min_api_version: ([]const u8)?;
    /// The Git commit of the source code that was used to build the daemon
    pub git_commit: ([]const u8)?;
    /// The version Go used to compile the daemon, and the version of the Go runtime in use.
    pub go_version: ([]const u8)?;
    /// The operating system that the daemon is running on (\"linux\" or \"windows\")
    pub os: ([]const u8)?;
    /// The architecture that the daemon is running on
    pub arch: ([]const u8)?;
    /// The kernel version (`uname -r`) that the daemon is running on.  This field is omitted when empty.
    pub kernel_version: ([]const u8)?;
    /// Indicates if the daemon is started with experimental features enabled.  This field is omitted when empty / false.
    pub experimental: bool?;
    /// The date and time that the daemon was compiled.
    pub build_time: ([]const u8)?;

    pub static fn default(): SystemVersion {
        return SystemVersion{
            .platform = null,
            .components = null,
            .version = null,
            .api_version = null,
            .min_api_version = null,
            .git_commit = null,
            .go_version = null,
            .os = null,
            .arch = null,
            .kernel_version = null,
            .experimental = null,
            .build_time = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 12;
    }
}

pub struct TaskSpecContainerSpecSecrets {
    pub file: TaskSpecContainerSpecFile?;
    /// SecretID represents the ID of the specific secret that we're referencing.
    pub secret_id: ([]const u8)?;
    /// SecretName is the name of the secret that this references, but this is just provided for lookup/display purposes. The secret in the reference will be identified by its ID.
    pub secret_name: ([]const u8)?;

    pub static fn default(): TaskSpecContainerSpecSecrets {
        return TaskSpecContainerSpecSecrets{
            .file = null,
            .secret_id = null,
            .secret_name = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct TaskSpecContainerSpecConfigs {
    pub file: TaskSpecContainerSpecFile1?;
    /// Runtime represents a target that is not mounted into the container but is used by the task  <p><br /><p>  > **Note**: `Configs.File` and `Configs.Runtime` are mutually > exclusive
    pub runtime: ([]const KeyValue)?;
    /// ConfigID represents the ID of the specific config that we're referencing.
    pub config_id: ([]const u8)?;
    /// ConfigName is the name of the config that this references, but this is just provided for lookup/display purposes. The config in the reference will be identified by its ID.
    pub config_name: ([]const u8)?;

    pub static fn default(): TaskSpecContainerSpecConfigs {
        return TaskSpecContainerSpecConfigs{
            .file = null,
            .runtime = null,
            .config_id = null,
            .config_name = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// Security options for the container
pub struct TaskSpecContainerSpecPrivileges {
    pub credential_spec: TaskSpecContainerSpecPrivilegesCredentialSpec?;
    pub se_linux_context: TaskSpecContainerSpecPrivilegesSeLinuxContext?;

    pub static fn default(): TaskSpecContainerSpecPrivileges {
        return TaskSpecContainerSpecPrivileges{
            .credential_spec = null,
            .se_linux_context = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct TaskSpecPlacementPreferences {
    pub spread: TaskSpecPlacementSpread?;

    pub static fn default(): TaskSpecPlacementPreferences {
        return TaskSpecPlacementPreferences{
            .spread = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct TaskStatus {
    pub timestamp: ([]const u8)?;
    pub state: TaskState?;
    pub message: ([]const u8)?;
    pub err: ([]const u8)?;
    pub container_status: TaskStatusContainerStatus?;

    pub static fn default(): TaskStatus {
        return TaskStatus{
            .timestamp = null,
            .state = null,
            .message = null,
            .err = null,
            .container_status = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// A container's resources (cgroups config, ulimits, etc)
pub struct Resources {
    /// An integer value representing this container's relative CPU weight versus other containers.
    pub cpu_shares: i64?;
    /// Memory limit in bytes.
    pub memory: i64?;
    /// Path to `cgroups` under which the container's `cgroup` is created. If the path is not absolute, the path is considered to be relative to the `cgroups` path of the init process. Cgroups are created if they do not already exist.
    pub cgroup_parent: ([]const u8)?;
    /// Block IO weight (relative weight).
    pub blkio_weight: u16?;
    /// Block IO weight (relative device weight) in the form:  ``` [{\"Path\": \"device_path\", \"Weight\": weight}] ```
    pub blkio_weight_device: ([]const ResourcesBlkioWeightDevice)?;
    /// Limit read rate (bytes per second) from a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_read_bps: ([]const ThrottleDevice)?;
    /// Limit write rate (bytes per second) to a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_write_bps: ([]const ThrottleDevice)?;
    /// Limit read rate (IO per second) from a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_read_iops: ([]const ThrottleDevice)?;
    /// Limit write rate (IO per second) to a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_write_iops: ([]const ThrottleDevice)?;
    /// The length of a CPU period in microseconds.
    pub cpu_period: i64?;
    /// Microseconds of CPU time that the container can get in a CPU period.
    pub cpu_quota: i64?;
    /// The length of a CPU real-time period in microseconds. Set to 0 to allocate no time allocated to real-time tasks.
    pub cpu_realtime_period: i64?;
    /// The length of a CPU real-time runtime in microseconds. Set to 0 to allocate no time allocated to real-time tasks.
    pub cpu_realtime_runtime: i64?;
    /// CPUs in which to allow execution (e.g., `0-3`, `0,1`).
    pub cpuset_cpus: ([]const u8)?;
    /// Memory nodes (MEMs) in which to allow execution (0-3, 0,1). Only effective on NUMA systems.
    pub cpuset_mems: ([]const u8)?;
    /// A list of devices to add to the container.
    pub devices: ([]const DeviceMapping)?;
    /// a list of cgroup rules to apply to the container
    pub device_cgroup_rules: ([]const []const u8)?;
    /// A list of requests for devices to be sent to device drivers.
    pub device_requests: ([]const DeviceRequest)?;
    /// Kernel memory limit in bytes.  <p><br /></p>  > **Deprecated**: This field is deprecated as the kernel 5.4 deprecated > `kmem.limit_in_bytes`.
    pub kernel_memory: i64?;
    /// Hard limit for kernel TCP buffer memory (in bytes).
    pub kernel_memory_tcp: i64?;
    /// Memory soft limit in bytes.
    pub memory_reservation: i64?;
    /// Total memory limit (memory + swap). Set as `-1` to enable unlimited swap.
    pub memory_swap: i64?;
    /// Tune a container's memory swappiness behavior. Accepts an integer between 0 and 100.
    pub memory_swappiness: i64?;
    /// CPU quota in units of 10<sup>-9</sup> CPUs.
    pub nano_cpus: i64?;
    /// Disable OOM Killer for the container.
    pub oom_kill_disable: bool?;
    /// Run an init inside the container that forwards signals and reaps processes. This field is omitted if empty, and the default (as configured on the daemon) is used.
    pub init_: bool?;
    /// Tune a container's PIDs limit. Set `0` or `-1` for unlimited, or `null` to not change.
    pub pids_limit: i64?;
    /// A list of resource limits to set in the container. For example:  ``` {\"Name\": \"nofile\", \"Soft\": 1024, \"Hard\": 2048} ```
    pub ulimits: ([]const ResourcesUlimits)?;
    /// The number of usable CPUs (Windows only).  On Windows Server containers, the processor resource controls are mutually exclusive. The order of precedence is `CPUCount` first, then `CPUShares`, and `CPUPercent` last.
    pub cpu_count: i64?;
    /// The usable percentage of the available CPUs (Windows only).  On Windows Server containers, the processor resource controls are mutually exclusive. The order of precedence is `CPUCount` first, then `CPUShares`, and `CPUPercent` last.
    pub cpu_percent: i64?;
    /// Maximum IOps for the container system drive (Windows only)
    pub io_maximum_iops: i64?;
    /// Maximum IO in bytes per second for the container system drive (Windows only).
    pub io_maximum_bandwidth: i64?;

    pub static fn default(): Resources {
        return Resources{
            .cpu_shares = null,
            .memory = null,
            .cgroup_parent = null,
            .blkio_weight = null,
            .blkio_weight_device = null,
            .blkio_device_read_bps = null,
            .blkio_device_write_bps = null,
            .blkio_device_read_iops = null,
            .blkio_device_write_iops = null,
            .cpu_period = null,
            .cpu_quota = null,
            .cpu_realtime_period = null,
            .cpu_realtime_runtime = null,
            .cpuset_cpus = null,
            .cpuset_mems = null,
            .devices = null,
            .device_cgroup_rules = null,
            .device_requests = null,
            .kernel_memory = null,
            .kernel_memory_tcp = null,
            .memory_reservation = null,
            .memory_swap = null,
            .memory_swappiness = null,
            .nano_cpus = null,
            .oom_kill_disable = null,
            .init_ = null,
            .pids_limit = null,
            .ulimits = null,
            .cpu_count = null,
            .cpu_percent = null,
            .io_maximum_iops = null,
            .io_maximum_bandwidth = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 32;
    }
}

pub struct Volume {
    /// Name of the volume.
    pub name: []const u8;
    /// Name of the volume driver used by the volume.
    pub driver: []const u8;
    /// Mount path of the volume on the host.
    pub mountpoint: []const u8;
    /// Date/Time the volume was created.
    pub created_at: ([]const u8)?;
    /// Low-level details about the volume, provided by the volume driver. Details are returned as a map with key/value pairs: `{\"key\":\"value\",\"key2\":\"value2\"}`.  The `Status` field is optional, and is omitted if the volume driver does not support this feature.
    pub status: ([]const KeyValue)?;
    /// User-defined key/value metadata.
    pub labels: []const KeyValue;
    /// The level at which the volume exists. Either `global` for cluster-wide, or `local` for machine level.
    pub scope: VolumeScopeEnum?;
    /// The driver specific options used when creating the volume.
    pub options: []const KeyValue;
    pub usage_data: VolumeUsageData?;

    pub static fn default(): Volume {
        return Volume{
            .name = "",
            .driver = "",
            .mountpoint = "",
            .created_at = null,
            .status = null,
            .labels = &.{},
            .scope = null,
            .options = &.{},
            .usage_data = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 9;
    }
}

pub struct Config {
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    pub created_at: ([]const u8)?;
    pub updated_at: ([]const u8)?;
    pub spec: ConfigSpec?;

    pub static fn default(): Config {
        return Config{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct Secret {
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    pub created_at: ([]const u8)?;
    pub updated_at: ([]const u8)?;
    pub spec: SecretSpec?;

    pub static fn default(): Secret {
        return Secret{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct Container {
    /// The ID or name of the container to connect to the network.
    pub container: ([]const u8)?;
    pub endpoint_config: EndpointSettings?;

    pub static fn default(): Container {
        return Container{
            .container = null,
            .endpoint_config = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ServiceEndpoint {
    pub spec: EndpointSpec?;
    pub ports: ([]const EndpointPortConfig)?;
    pub virtual_i_ps: ([]const ServiceEndpointVirtualIPs)?;

    pub static fn default(): ServiceEndpoint {
        return ServiceEndpoint{
            .spec = null,
            .ports = null,
            .virtual_i_ps = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// NodeDescription encapsulates the properties of the Node as reported by the agent.
pub struct NodeDescription {
    pub hostname: ([]const u8)?;
    pub platform: Platform?;
    pub resources: ResourceObject?;
    pub engine: EngineDescription?;
    pub tls_info: TlsInfo?;

    pub static fn default(): NodeDescription {
        return NodeDescription{
            .hostname = null,
            .platform = null,
            .resources = null,
            .engine = null,
            .tls_info = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct Image {
    pub id: []const u8;
    pub repo_tags: ([]const []const u8)?;
    pub repo_digests: ([]const []const u8)?;
    pub parent: []const u8;
    pub comment: []const u8;
    pub created: []const u8;
    pub container: []const u8;
    pub container_config: ContainerConfig?;
    pub docker_version: []const u8;
    pub author: []const u8;
    pub config: ContainerConfig?;
    pub architecture: []const u8;
    pub os: []const u8;
    pub os_version: ([]const u8)?;
    pub size: i64;
    pub virtual_size: i64;
    pub graph_driver: GraphDriverData;
    pub root_fs: ImageRootFs;
    pub metadata: ImageMetadata?;

    pub static fn default(): Image {
        return Image{
            .id = "",
            .repo_tags = null,
            .repo_digests = null,
            .parent = "",
            .comment = "",
            .created = "",
            .container = "",
            .container_config = null,
            .docker_version = "",
            .author = "",
            .config = null,
            .architecture = "",
            .os = "",
            .os_version = null,
            .size = 0,
            .virtual_size = 0,
            .graph_driver = GraphDriverData.default(),
            .root_fs = ImageRootFs.default(),
            .metadata = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 19;
    }
}

/// ContainerState stores container's running state. It's part of ContainerJSONBase and will be returned by the \"inspect\" command.
pub struct ContainerState {
    /// String representation of the container state. Can be one of \"created\", \"running\", \"paused\", \"restarting\", \"removing\", \"exited\", or \"dead\".
    pub status: ContainerStateStatusEnum?;
    /// Whether this container is running.  Note that a running container can be _paused_. The `Running` and `Paused` booleans are not mutually exclusive:  When pausing a container (on Linux), the freezer cgroup is used to suspend all processes in the container. Freezing the process requires the process to be running. As a result, paused containers are both `Running` _and_ `Paused`.  Use the `Status` field instead to determine if a container's state is \"running\".
    pub running: bool?;
    /// Whether this container is paused.
    pub paused: bool?;
    /// Whether this container is restarting.
    pub restarting: bool?;
    /// Whether this container has been killed because it ran out of memory.
    pub oom_killed: bool?;
    pub dead: bool?;
    /// The process ID of this container
    pub pid: i64?;
    /// The last exit code of this container
    pub exit_code: i64?;
    pub error_: ([]const u8)?;
    /// The time when this container was last started.
    pub started_at: ([]const u8)?;
    /// The time when this container last exited.
    pub finished_at: ([]const u8)?;
    pub health: Health?;

    pub static fn default(): ContainerState {
        return ContainerState{
            .status = null,
            .running = null,
            .paused = null,
            .restarting = null,
            .oom_killed = null,
            .dead = null,
            .pid = null,
            .exit_code = null,
            .error_ = null,
            .started_at = null,
            .finished_at = null,
            .health = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 12;
    }
}

pub struct Mount {
    /// Container path.
    pub target: ([]const u8)?;
    /// Mount source (e.g. a volume name, a host path).
    pub source: ([]const u8)?;
    /// The mount type. Available types:  - `bind` Mounts a file or directory from the host into the container. Must exist prior to creating the container. - `volume` Creates a volume with the given name and options (or uses a pre-existing volume with the same name and options). These are **not** removed when the container is removed. - `tmpfs` Create a tmpfs with the given options. The mount source cannot be specified for tmpfs. - `npipe` Mounts a named pipe from the host into the container. Must exist prior to creating the container.
    pub typ: MountTypeEnum?;
    /// Whether the mount should be read-only.
    pub read_only: bool?;
    /// The consistency requirement for the mount: `default`, `consistent`, `cached`, or `delegated`.
    pub consistency: ([]const u8)?;
    pub bind_options: MountBindOptions?;
    pub volume_options: MountVolumeOptions?;
    pub tmpfs_options: MountTmpfsOptions?;

    pub static fn default(): Mount {
        return Mount{
            .target = null,
            .source = null,
            .typ = null,
            .read_only = null,
            .consistency = null,
            .bind_options = null,
            .volume_options = null,
            .tmpfs_options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

/// The config of a plugin.
pub struct PluginConfig {
    /// Docker Version used to create the plugin
    pub docker_version: ([]const u8)?;
    pub description: []const u8;
    pub documentation: []const u8;
    pub interface_: PluginConfigInterface;
    pub entrypoint: []const []const u8;
    pub work_dir: []const u8;
    pub user: PluginConfigUser?;
    pub network: PluginConfigNetwork;
    pub linux: PluginConfigLinux;
    pub propagated_mount: []const u8;
    pub ipc_host: bool;
    pub pid_host: bool;
    pub mounts: []const PluginMount;
    pub env: []const PluginEnv;
    pub args: PluginConfigArgs;
    pub rootfs: PluginConfigRootfs?;

    pub static fn default(): PluginConfig {
        return PluginConfig{
            .docker_version = null,
            .description = "",
            .documentation = "",
            .interface_ = PluginConfigInterface.default(),
            .entrypoint = &.{},
            .work_dir = "",
            .user = null,
            .network = PluginConfigNetwork.default(),
            .linux = PluginConfigLinux.default(),
            .propagated_mount = "",
            .ipc_host = false,
            .pid_host = false,
            .mounts = &.{},
            .env = &.{},
            .args = PluginConfigArgs.default(),
            .rootfs = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 16;
    }
}

/// User modifiable swarm configuration.
pub struct SwarmSpec {
    /// Name of the swarm.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    pub orchestration: SwarmSpecOrchestration?;
    pub raft: SwarmSpecRaft?;
    pub dispatcher: SwarmSpecDispatcher?;
    pub ca_config: SwarmSpecCaConfig?;
    pub encryption_config: SwarmSpecEncryptionConfig?;
    pub task_defaults: SwarmSpecTaskDefaults?;

    pub static fn default(): SwarmSpec {
        return SwarmSpec{
            .name = null,
            .labels = null,
            .orchestration = null,
            .raft = null,
            .dispatcher = null,
            .ca_config = null,
            .encryption_config = null,
            .task_defaults = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

pub struct TaskSpecPlacement {
    /// An array of constraint expressions to limit the set of nodes where a task can be scheduled. Constraint expressions can either use a _match_ (`==`) or _exclude_ (`!=`) rule. Multiple constraints find nodes that satisfy every expression (AND match). Constraints can match node or Docker Engine labels as follows:  node attribute       | matches                        | example ---------------------|--------------------------------|----------------------------------------------- `node.id`            | Node ID                        | `node.id==2ivku8v2gvtg4` `node.hostname`      | Node hostname                  | `node.hostname!=node-2` `node.role`          | Node role (`manager`/`worker`) | `node.role==manager` `node.platform.os`   | Node operating system          | `node.platform.os==windows` `node.platform.arch` | Node architecture              | `node.platform.arch==x86_64` `node.labels`        | User-defined node labels       | `node.labels.security==high` `engine.labels`      | Docker Engine's labels         | `engine.labels.operatingsystem==ubuntu-14.04`  `engine.labels` apply to Docker Engine labels like operating system, drivers, etc. Swarm administrators add `node.labels` for operational purposes by using the [`node update endpoint`](#operation/NodeUpdate).
    pub constraints: ([]const []const u8)?;
    /// Preferences provide a way to make the scheduler aware of factors such as topology. They are provided in order from highest to lowest precedence.
    pub preferences: ([]const TaskSpecPlacementPreferences)?;
    /// Maximum number of replicas for per node (default value is 0, which is unlimited)
    pub max_replicas: i64?;
    /// Platforms stores all the platforms that the service's image can run on. This field is used in the platform filter for scheduling. If empty, then the platform filter is off, meaning there are no scheduling restrictions.
    pub platforms: ([]const Platform)?;

    pub static fn default(): TaskSpecPlacement {
        return TaskSpecPlacement{
            .constraints = null,
            .preferences = null,
            .max_replicas = null,
            .platforms = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct SystemDataUsageResponse {
    pub layers_size: i64?;
    pub images: ([]const ImageSummary)?;
    pub containers: ([]const []const u8)?;
    pub volumes: ([]const Volume)?;
    pub build_cache: ([]const BuildCache)?;

    pub static fn default(): SystemDataUsageResponse {
        return SystemDataUsageResponse{
            .layers_size = null,
            .images = null,
            .containers = null,
            .volumes = null,
            .build_cache = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// Volume list response
pub struct VolumeListResponse {
    /// List of volumes
    pub volumes: []const Volume;
    /// Warnings that occurred when fetching the list of volumes.
    pub warnings: []const []const u8;

    pub static fn default(): VolumeListResponse {
        return VolumeListResponse{
            .volumes = &.{},
            .warnings = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct Node {
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    /// Date and time at which the node was added to the swarm in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub created_at: ([]const u8)?;
    /// Date and time at which the node was last updated in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub updated_at: ([]const u8)?;
    pub spec: NodeSpec?;
    pub description: NodeDescription?;
    pub status: NodeStatus?;
    pub manager_status: ManagerStatus?;

    pub static fn default(): Node {
        return Node{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
            .description = null,
            .status = null,
            .manager_status = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

pub struct ContainerSummaryInner {
    /// The ID of this container
    pub id: ([]const u8)?;
    /// The names that this container has been given
    pub names: ([]const []const u8)?;
    /// The name of the image used when creating this container
    pub image: ([]const u8)?;
    /// The ID of the image that this container was created from
    pub image_id: ([]const u8)?;
    /// Command to run when starting the container
    pub command: ([]const u8)?;
    /// When the container was created
    pub created: i64?;
    /// The ports exposed by this container
    pub ports: ([]const Port)?;
    /// The size of files that have been created or changed by this container
    pub size_rw: i64?;
    /// The total size of all the files in this container
    pub size_root_fs: i64?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    /// The state of this container (e.g. `Exited`)
    pub state: ([]const u8)?;
    /// Additional human-readable status of this container (e.g. `Exit 0`)
    pub status: ([]const u8)?;
    pub host_config: ContainerSummaryInnerHostConfig?;
    pub network_settings: ContainerSummaryInnerNetworkSettings?;
    pub mounts: ([]const Mount)?;

    pub static fn default(): ContainerSummaryInner {
        return ContainerSummaryInner{
            .id = null,
            .names = null,
            .image = null,
            .image_id = null,
            .command = null,
            .created = null,
            .ports = null,
            .size_rw = null,
            .size_root_fs = null,
            .labels = null,
            .state = null,
            .status = null,
            .host_config = null,
            .network_settings = null,
            .mounts = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 15;
    }
}

/// Container configuration that depends on the host we are running on
pub struct HostConfig {
    /// An integer value representing this container's relative CPU weight versus other containers.
    pub cpu_shares: i64?;
    /// Memory limit in bytes.
    pub memory: i64?;
    /// Path to `cgroups` under which the container's `cgroup` is created. If the path is not absolute, the path is considered to be relative to the `cgroups` path of the init process. Cgroups are created if they do not already exist.
    pub cgroup_parent: ([]const u8)?;
    /// Block IO weight (relative weight).
    pub blkio_weight: u16?;
    /// Block IO weight (relative device weight) in the form:  ``` [{\"Path\": \"device_path\", \"Weight\": weight}] ```
    pub blkio_weight_device: ([]const ResourcesBlkioWeightDevice)?;
    /// Limit read rate (bytes per second) from a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_read_bps: ([]const ThrottleDevice)?;
    /// Limit write rate (bytes per second) to a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_write_bps: ([]const ThrottleDevice)?;
    /// Limit read rate (IO per second) from a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_read_iops: ([]const ThrottleDevice)?;
    /// Limit write rate (IO per second) to a device, in the form:  ``` [{\"Path\": \"device_path\", \"Rate\": rate}] ```
    pub blkio_device_write_iops: ([]const ThrottleDevice)?;
    /// The length of a CPU period in microseconds.
    pub cpu_period: i64?;
    /// Microseconds of CPU time that the container can get in a CPU period.
    pub cpu_quota: i64?;
    /// The length of a CPU real-time period in microseconds. Set to 0 to allocate no time allocated to real-time tasks.
    pub cpu_realtime_period: i64?;
    /// The length of a CPU real-time runtime in microseconds. Set to 0 to allocate no time allocated to real-time tasks.
    pub cpu_realtime_runtime: i64?;
    /// CPUs in which to allow execution (e.g., `0-3`, `0,1`).
    pub cpuset_cpus: ([]const u8)?;
    /// Memory nodes (MEMs) in which to allow execution (0-3, 0,1). Only effective on NUMA systems.
    pub cpuset_mems: ([]const u8)?;
    /// A list of devices to add to the container.
    pub devices: ([]const DeviceMapping)?;
    /// a list of cgroup rules to apply to the container
    pub device_cgroup_rules: ([]const []const u8)?;
    /// A list of requests for devices to be sent to device drivers.
    pub device_requests: ([]const DeviceRequest)?;
    /// Kernel memory limit in bytes.  <p><br /></p>  > **Deprecated**: This field is deprecated as the kernel 5.4 deprecated > `kmem.limit_in_bytes`.
    pub kernel_memory: i64?;
    /// Hard limit for kernel TCP buffer memory (in bytes).
    pub kernel_memory_tcp: i64?;
    /// Memory soft limit in bytes.
    pub memory_reservation: i64?;
    /// Total memory limit (memory + swap). Set as `-1` to enable unlimited swap.
    pub memory_swap: i64?;
    /// Tune a container's memory swappiness behavior. Accepts an integer between 0 and 100.
    pub memory_swappiness: i64?;
    /// CPU quota in units of 10<sup>-9</sup> CPUs.
    pub nano_cpus: i64?;
    /// Disable OOM Killer for the container.
    pub oom_kill_disable: bool?;
    /// Run an init inside the container that forwards signals and reaps processes. This field is omitted if empty, and the default (as configured on the daemon) is used.
    pub init_: bool?;
    /// Tune a container's PIDs limit. Set `0` or `-1` for unlimited, or `null` to not change.
    pub pids_limit: i64?;
    /// A list of resource limits to set in the container. For example:  ``` {\"Name\": \"nofile\", \"Soft\": 1024, \"Hard\": 2048} ```
    pub ulimits: ([]const ResourcesUlimits)?;
    /// The number of usable CPUs (Windows only).  On Windows Server containers, the processor resource controls are mutually exclusive. The order of precedence is `CPUCount` first, then `CPUShares`, and `CPUPercent` last.
    pub cpu_count: i64?;
    /// The usable percentage of the available CPUs (Windows only).  On Windows Server containers, the processor resource controls are mutually exclusive. The order of precedence is `CPUCount` first, then `CPUShares`, and `CPUPercent` last.
    pub cpu_percent: i64?;
    /// Maximum IOps for the container system drive (Windows only)
    pub io_maximum_iops: i64?;
    /// Maximum IO in bytes per second for the container system drive (Windows only).
    pub io_maximum_bandwidth: i64?;
    /// A list of volume bindings for this container. Each volume binding is a string in one of these forms:  - `host-src:container-dest[:options]` to bind-mount a host path   into the container. Both `host-src`, and `container-dest` must   be an _absolute_ path. - `volume-name:container-dest[:options]` to bind-mount a volume   managed by a volume driver into the container. `container-dest`   must be an _absolute_ path.  `options` is an optional, comma-delimited list of:  - `nocopy` disables automatic copying of data from the container   path to the volume. The `nocopy` flag only applies to named volumes. - `[ro|rw]` mounts a volume read-only or read-write, respectively.   If omitted or set to `rw`, volumes are mounted read-write. - `[z|Z]` applies SELinux labels to allow or deny multiple containers   to read and write to the same volume.     - `z`: a _shared_ content label is applied to the content. This       label indicates that multiple containers can share the volume       content, for both reading and writing.     - `Z`: a _private unshared_ label is applied to the content.       This label indicates that only the current container can use       a private volume. Labeling systems such as SELinux require       proper labels to be placed on volume content that is mounted       into a container. Without a label, the security system can       prevent a container's processes from using the content. By       default, the labels set by the host operating system are not       modified. - `[[r]shared|[r]slave|[r]private]` specifies mount   [propagation behavior](https://www.kernel.org/doc/Documentation/filesystems/sharedsubtree.txt).   This only applies to bind-mounted volumes, not internal volumes   or named volumes. Mount propagation requires the source mount   point (the location where the source directory is mounted in the   host operating system) to have the correct propagation properties.   For shared volumes, the source mount point must be set to `shared`.   For slave volumes, the mount must be set to either `shared` or   `slave`.
    pub binds: ([]const []const u8)?;
    /// Path to a file where the container ID is written
    pub container_id_file: ([]const u8)?;
    pub log_config: HostConfigLogConfig?;
    /// Network mode to use for this container. Supported standard values are: `bridge`, `host`, `none`, and `container:<name|id>`. Any other value is taken as a custom network's name to which this container should connect to.
    pub network_mode: ([]const u8)?;
    pub port_bindings: ([]const u8)?;
    pub restart_policy: RestartPolicy?;
    /// Automatically remove the container when the container's process exits. This has no effect if `RestartPolicy` is set.
    pub auto_remove: bool?;
    /// Driver that this container uses to mount volumes.
    pub volume_driver: ([]const u8)?;
    /// A list of volumes to inherit from another container, specified in the form `<container name>[:<ro|rw>]`.
    pub volumes_from: ([]const []const u8)?;
    /// Specification for mounts to be added to the container.
    pub mounts: ([]const Mount)?;
    /// A list of kernel capabilities to add to the container. Conflicts with option 'Capabilities'.
    pub cap_add: ([]const []const u8)?;
    /// A list of kernel capabilities to drop from the container. Conflicts with option 'Capabilities'.
    pub cap_drop: ([]const []const u8)?;
    /// cgroup namespace mode for the container. Possible values are:  - `\"private\"`: the container runs in its own private cgroup namespace - `\"host\"`: use the host system's cgroup namespace  If not specified, the daemon default is used, which can either be `\"private\"` or `\"host\"`, depending on daemon version, kernel support and configuration.
    pub cgroupns_mode: HostConfigCgroupnsModeEnum?;
    /// A list of DNS servers for the container to use.
    pub dns: ([]const []const u8)?;
    /// A list of DNS options.
    pub dns_options: ([]const []const u8)?;
    /// A list of DNS search domains.
    pub dns_search: ([]const []const u8)?;
    /// A list of hostnames/IP mappings to add to the container's `/etc/hosts` file. Specified in the form `[\"hostname:IP\"]`.
    pub extra_hosts: ([]const []const u8)?;
    /// A list of additional groups that the container process will run as.
    pub group_add: ([]const []const u8)?;
    /// IPC sharing mode for the container. Possible values are:  - `\"none\"`: own private IPC namespace, with /dev/shm not mounted - `\"private\"`: own private IPC namespace - `\"shareable\"`: own private IPC namespace, with a possibility to share it with other containers - `\"container:<name|id>\"`: join another (shareable) container's IPC namespace - `\"host\"`: use the host system's IPC namespace  If not specified, daemon default is used, which can either be `\"private\"` or `\"shareable\"`, depending on daemon version and configuration.
    pub ipc_mode: ([]const u8)?;
    /// Cgroup to use for the container.
    pub cgroup: ([]const u8)?;
    /// A list of links for the container in the form `container_name:alias`.
    pub links: ([]const []const u8)?;
    /// An integer value containing the score given to the container in order to tune OOM killer preferences.
    pub oom_score_adj: i64?;
    /// Set the PID (Process) Namespace mode for the container. It can be either:  - `\"container:<name|id>\"`: joins another container's PID namespace - `\"host\"`: use the host's PID namespace inside the container
    pub pid_mode: ([]const u8)?;
    /// Gives the container full access to the host.
    pub privileged: bool?;
    /// Allocates an ephemeral host port for all of a container's exposed ports.  Ports are de-allocated when the container stops and allocated when the container starts. The allocated port might be changed when restarting the container.  The port is selected from the ephemeral port range that depends on the kernel. For example, on Linux the range is defined by `/proc/sys/net/ipv4/ip_local_port_range`.
    pub publish_all_ports: bool?;
    /// Mount the container's root filesystem as read only.
    pub readonly_rootfs: bool?;
    /// A list of string values to customize labels for MLS systems, such as SELinux.
    pub security_opt: ([]const []const u8)?;
    /// Storage driver options for this container, in the form `{\"size\": \"120G\"}`.
    pub storage_opt: ([]const KeyValue)?;
    /// A map of container directories which should be replaced by tmpfs mounts, and their corresponding mount options. For example:  ``` { \"/run\": \"rw,noexec,nosuid,size=65536k\" } ```
    pub tmpfs: ([]const KeyValue)?;
    /// UTS namespace to use for the container.
    pub uts_mode: ([]const u8)?;
    /// Sets the usernamespace mode for the container when usernamespace remapping option is enabled.
    pub userns_mode: ([]const u8)?;
    /// Size of `/dev/shm` in bytes. If omitted, the system uses 64MB.
    pub shm_size: usize?;
    /// A list of kernel parameters (sysctls) to set in the container. For example:  ``` {\"net.ipv4.ip_forward\": \"1\"} ```
    pub sysctls: ([]const KeyValue)?;
    /// Runtime to use with this container.
    pub runtime: ([]const u8)?;
    /// Initial console size, as an `[height, width]` array. (Windows only)
    pub console_size: ([]const i32)?;
    /// Isolation technology of the container. (Windows only)
    pub isolation: HostConfigIsolationEnum?;
    /// The list of paths to be masked inside the container (this overrides the default set of paths).
    pub masked_paths: ([]const []const u8)?;
    /// The list of paths to be set as read-only inside the container (this overrides the default set of paths).
    pub readonly_paths: ([]const []const u8)?;

    pub static fn default(): HostConfig {
        return HostConfig{
            .cpu_shares = null,
            .memory = null,
            .cgroup_parent = null,
            .blkio_weight = null,
            .blkio_weight_device = null,
            .blkio_device_read_bps = null,
            .blkio_device_write_bps = null,
            .blkio_device_read_iops = null,
            .blkio_device_write_iops = null,
            .cpu_period = null,
            .cpu_quota = null,
            .cpu_realtime_period = null,
            .cpu_realtime_runtime = null,
            .cpuset_cpus = null,
            .cpuset_mems = null,
            .devices = null,
            .device_cgroup_rules = null,
            .device_requests = null,
            .kernel_memory = null,
            .kernel_memory_tcp = null,
            .memory_reservation = null,
            .memory_swap = null,
            .memory_swappiness = null,
            .nano_cpus = null,
            .oom_kill_disable = null,
            .init_ = null,
            .pids_limit = null,
            .ulimits = null,
            .cpu_count = null,
            .cpu_percent = null,
            .io_maximum_iops = null,
            .io_maximum_bandwidth = null,
            .binds = null,
            .container_id_file = null,
            .log_config = null,
            .network_mode = null,
            .port_bindings = null,
            .restart_policy = null,
            .auto_remove = null,
            .volume_driver = null,
            .volumes_from = null,
            .mounts = null,
            .cap_add = null,
            .cap_drop = null,
            .cgroupns_mode = null,
            .dns = null,
            .dns_options = null,
            .dns_search = null,
            .extra_hosts = null,
            .group_add = null,
            .ipc_mode = null,
            .cgroup = null,
            .links = null,
            .oom_score_adj = null,
            .pid_mode = null,
            .privileged = null,
            .publish_all_ports = null,
            .readonly_rootfs = null,
            .security_opt = null,
            .storage_opt = null,
            .tmpfs = null,
            .uts_mode = null,
            .userns_mode = null,
            .shm_size = null,
            .sysctls = null,
            .runtime = null,
            .console_size = null,
            .isolation = null,
            .masked_paths = null,
            .readonly_paths = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 70;
    }
}

/// Container spec for the service.  <p><br /></p>  > **Note**: ContainerSpec, NetworkAttachmentSpec, and PluginSpec are > mutually exclusive. PluginSpec is only used when the Runtime field > is set to `plugin`. NetworkAttachmentSpec is used when the Runtime > field is set to `attachment`.
pub struct TaskSpecContainerSpec {
    /// The image name to use for the container
    pub image: ([]const u8)?;
    /// User-defined key/value data.
    pub labels: ([]const KeyValue)?;
    /// The command to be run in the image.
    pub command: ([]const []const u8)?;
    /// Arguments to the command.
    pub args: ([]const []const u8)?;
    /// The hostname to use for the container, as a valid [RFC 1123](https://tools.ietf.org/html/rfc1123) hostname.
    pub hostname: ([]const u8)?;
    /// A list of environment variables in the form `VAR=value`.
    pub env: ([]const []const u8)?;
    /// The working directory for commands to run in.
    pub dir: ([]const u8)?;
    /// The user inside the container.
    pub user: ([]const u8)?;
    /// A list of additional groups that the container process will run as.
    pub groups: ([]const []const u8)?;
    pub privileges: TaskSpecContainerSpecPrivileges?;
    /// Whether a pseudo-TTY should be allocated.
    pub tty: bool?;
    /// Open `stdin`
    pub open_stdin: bool?;
    /// Mount the container's root filesystem as read only.
    pub read_only: bool?;
    /// Specification for mounts to be added to containers created as part of the service.
    pub mounts: ([]const Mount)?;
    /// Signal to stop the container.
    pub stop_signal: ([]const u8)?;
    /// Amount of time to wait for the container to terminate before forcefully killing it.
    pub stop_grace_period: i64?;
    pub health_check: HealthConfig?;
    /// A list of hostname/IP mappings to add to the container's `hosts` file. The format of extra hosts is specified in the [hosts(5)](http://man7.org/linux/man-pages/man5/hosts.5.html) man page:      IP_address canonical_hostname [aliases...]
    pub hosts: ([]const []const u8)?;
    pub dns_config: TaskSpecContainerSpecDnsConfig?;
    /// Secrets contains references to zero or more secrets that will be exposed to the service.
    pub secrets: ([]const TaskSpecContainerSpecSecrets)?;
    /// Configs contains references to zero or more configs that will be exposed to the service.
    pub configs: ([]const TaskSpecContainerSpecConfigs)?;
    /// Isolation technology of the containers running the service. (Windows only)
    pub isolation: TaskSpecContainerSpecIsolationEnum?;
    /// Run an init inside the container that forwards signals and reaps processes. This field is omitted if empty, and the default (as configured on the daemon) is used.
    pub init_: bool?;
    /// Set kernel namedspaced parameters (sysctls) in the container. The Sysctls option on services accepts the same sysctls as the are supported on containers. Note that while the same sysctls are supported, no guarantees or checks are made about their suitability for a clustered environment, and it's up to the user to determine whether a given sysctl will work properly in a Service.
    pub sysctls: ([]const KeyValue)?;
    /// A list of kernel capabilities to add to the default set for the container.
    pub capability_add: ([]const []const u8)?;
    /// A list of kernel capabilities to drop from the default set for the container.
    pub capability_drop: ([]const []const u8)?;
    /// A list of resource limits to set in the container. For example: `{\"Name\": \"nofile\", \"Soft\": 1024, \"Hard\": 2048}`\"
    pub ulimits: ([]const ResourcesUlimits)?;

    pub static fn default(): TaskSpecContainerSpec {
        return TaskSpecContainerSpec{
            .image = null,
            .labels = null,
            .command = null,
            .args = null,
            .hostname = null,
            .env = null,
            .dir = null,
            .user = null,
            .groups = null,
            .privileges = null,
            .tty = null,
            .open_stdin = null,
            .read_only = null,
            .mounts = null,
            .stop_signal = null,
            .stop_grace_period = null,
            .health_check = null,
            .hosts = null,
            .dns_config = null,
            .secrets = null,
            .configs = null,
            .isolation = null,
            .init_ = null,
            .sysctls = null,
            .capability_add = null,
            .capability_drop = null,
            .ulimits = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 27;
    }
}

/// A plugin for the Engine API
pub struct Plugin {
    pub id: ([]const u8)?;
    pub name: []const u8;
    /// True if the plugin is running. False if the plugin is not running, only installed.
    pub enabled: bool;
    pub settings: PluginSettings;
    /// plugin remote reference used to push/pull the plugin
    pub plugin_reference: ([]const u8)?;
    pub config: PluginConfig;

    pub static fn default(): Plugin {
        return Plugin{
            .id = null,
            .name = "",
            .enabled = false,
            .settings = PluginSettings.default(),
            .plugin_reference = null,
            .config = PluginConfig.default(),
        };
    }

    pub static fn fieldCount(): usize {
        return 6;
    }
}

pub struct Body1 {
    /// Listen address used for inter-manager communication, as well as determining the networking interface used for the VXLAN Tunnel Endpoint (VTEP). This can either be an address/port combination in the form `192.168.1.1:4567`, or an interface followed by a port number, like `eth0:4567`. If the port number is omitted, the default swarm listening port is used.
    pub listen_addr: ([]const u8)?;
    /// Externally reachable address advertised to other nodes. This can either be an address/port combination in the form `192.168.1.1:4567`, or an interface followed by a port number, like `eth0:4567`. If the port number is omitted, the port number from the listen address is used. If `AdvertiseAddr` is not specified, it will be automatically detected when possible.
    pub advertise_addr: ([]const u8)?;
    /// Address or interface to use for data path traffic (format: `<ip|interface>`), for example,  `192.168.1.1`, or an interface, like `eth0`. If `DataPathAddr` is unspecified, the same address as `AdvertiseAddr` is used.  The `DataPathAddr` specifies the address that global scope network drivers will publish towards other  nodes in order to reach the containers running on this node. Using this parameter it is possible to separate the container data traffic from the management traffic of the cluster.
    pub data_path_addr: ([]const u8)?;
    /// DataPathPort specifies the data path port number for data traffic. Acceptable port range is 1024 to 49151. if no port is set or is set to 0, default port 4789 will be used.
    pub data_path_port: u32?;
    /// Default Address Pool specifies default subnet pools for global scope networks.
    pub default_addr_pool: ([]const []const u8)?;
    /// Force creation of a new swarm.
    pub force_new_cluster: bool?;
    /// SubnetSize specifies the subnet size of the networks created from the default subnet pool.
    pub subnet_size: u32?;
    pub spec: SwarmSpec?;

    pub static fn default(): Body1 {
        return Body1{
            .listen_addr = null,
            .advertise_addr = null,
            .data_path_addr = null,
            .data_path_port = null,
            .default_addr_pool = null,
            .force_new_cluster = null,
            .subnet_size = null,
            .spec = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

/// ClusterInfo represents information about the swarm as is returned by the \"/info\" endpoint. Join-tokens are not included.
pub struct ClusterInfo {
    /// The ID of the swarm.
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    /// Date and time at which the swarm was initialised in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub created_at: ([]const u8)?;
    /// Date and time at which the swarm was last updated in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub updated_at: ([]const u8)?;
    pub spec: SwarmSpec?;
    pub tls_info: TlsInfo?;
    /// Whether there is currently a root CA rotation in progress for the swarm
    pub root_rotation_in_progress: bool?;
    /// DataPathPort specifies the data path port number for data traffic. Acceptable port range is 1024 to 49151. If no port is set or is set to 0, the default port (4789) is used.
    pub data_path_port: u32?;
    /// Default Address Pool specifies default subnet pools for global scope networks.
    pub default_addr_pool: ([]const []const u8)?;
    /// SubnetSize specifies the subnet size of the networks created from the default subnet pool.
    pub subnet_size: u32?;

    pub static fn default(): ClusterInfo {
        return ClusterInfo{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
            .tls_info = null,
            .root_rotation_in_progress = null,
            .data_path_port = null,
            .default_addr_pool = null,
            .subnet_size = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

pub struct Swarm {
    /// The ID of the swarm.
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    /// Date and time at which the swarm was initialised in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub created_at: ([]const u8)?;
    /// Date and time at which the swarm was last updated in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub updated_at: ([]const u8)?;
    pub spec: SwarmSpec?;
    pub tls_info: TlsInfo?;
    /// Whether there is currently a root CA rotation in progress for the swarm
    pub root_rotation_in_progress: bool?;
    /// DataPathPort specifies the data path port number for data traffic. Acceptable port range is 1024 to 49151. If no port is set or is set to 0, the default port (4789) is used.
    pub data_path_port: u32?;
    /// Default Address Pool specifies default subnet pools for global scope networks.
    pub default_addr_pool: ([]const []const u8)?;
    /// SubnetSize specifies the subnet size of the networks created from the default subnet pool.
    pub subnet_size: u32?;
    pub join_tokens: JoinTokens?;

    pub static fn default(): Swarm {
        return Swarm{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
            .tls_info = null,
            .root_rotation_in_progress = null,
            .data_path_port = null,
            .default_addr_pool = null,
            .subnet_size = null,
            .join_tokens = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 11;
    }
}

pub struct ContainerInspectResponse {
    /// The ID of the container
    pub id: ([]const u8)?;
    /// The time the container was created
    pub created: ([]const u8)?;
    /// The path to the command being run
    pub path: ([]const u8)?;
    /// The arguments to the command being run
    pub args: ([]const []const u8)?;
    pub state: ContainerState?;
    /// The container's image ID
    pub image: ([]const u8)?;
    pub resolv_conf_path: ([]const u8)?;
    pub hostname_path: ([]const u8)?;
    pub hosts_path: ([]const u8)?;
    pub log_path: ([]const u8)?;
    pub name: ([]const u8)?;
    pub restart_count: i64?;
    pub driver: ([]const u8)?;
    pub platform: ([]const u8)?;
    pub mount_label: ([]const u8)?;
    pub process_label: ([]const u8)?;
    pub app_armor_profile: ([]const u8)?;
    /// IDs of exec instances that are running in the container.
    pub exec_ids: ([]const []const u8)?;
    pub host_config: HostConfig?;
    pub graph_driver: GraphDriverData?;
    /// The size of files that have been created or changed by this container.
    pub size_rw: i64?;
    /// The total size of all the files in this container.
    pub size_root_fs: i64?;
    pub mounts: ([]const MountPoint)?;
    pub config: ContainerConfig?;
    pub network_settings: NetworkSettings?;

    pub static fn default(): ContainerInspectResponse {
        return ContainerInspectResponse{
            .id = null,
            .created = null,
            .path = null,
            .args = null,
            .state = null,
            .image = null,
            .resolv_conf_path = null,
            .hostname_path = null,
            .hosts_path = null,
            .log_path = null,
            .name = null,
            .restart_count = null,
            .driver = null,
            .platform = null,
            .mount_label = null,
            .process_label = null,
            .app_armor_profile = null,
            .exec_ids = null,
            .host_config = null,
            .graph_driver = null,
            .size_rw = null,
            .size_root_fs = null,
            .mounts = null,
            .config = null,
            .network_settings = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 25;
    }
}

/// User modifiable task configuration.
pub struct TaskSpec {
    pub plugin_spec: TaskSpecPluginSpec?;
    pub container_spec: TaskSpecContainerSpec?;
    pub network_attachment_spec: TaskSpecNetworkAttachmentSpec?;
    pub resources: TaskSpecResources?;
    pub restart_policy: TaskSpecRestartPolicy?;
    pub placement: TaskSpecPlacement?;
    /// A counter that triggers an update even if no relevant parameters have been changed.
    pub force_update: i64?;
    /// Runtime is the type of runtime specified for the task executor.
    pub runtime: ([]const u8)?;
    /// Specifies which networks the service should attach to.
    pub networks: ([]const NetworkAttachmentConfig)?;
    pub log_driver: TaskSpecLogDriver?;

    pub static fn default(): TaskSpec {
        return TaskSpec{
            .plugin_spec = null,
            .container_spec = null,
            .network_attachment_spec = null,
            .resources = null,
            .restart_policy = null,
            .placement = null,
            .force_update = null,
            .runtime = null,
            .networks = null,
            .log_driver = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

/// Represents generic information about swarm.
pub struct SwarmInfo {
    /// Unique identifier of for this node in the swarm.
    pub node_id: ([]const u8)?;
    /// IP address at which this node can be reached by other nodes in the swarm.
    pub node_addr: ([]const u8)?;
    pub local_node_state: LocalNodeState?;
    pub control_available: bool?;
    pub error_: ([]const u8)?;
    /// List of ID's and addresses of other managers in the swarm.
    pub remote_managers: ([]const PeerNode)?;
    /// Total number of nodes in the swarm.
    pub nodes: i64?;
    /// Total number of managers in the swarm.
    pub managers: i64?;
    pub cluster: ClusterInfo?;

    pub static fn default(): SwarmInfo {
        return SwarmInfo{
            .node_id = null,
            .node_addr = null,
            .local_node_state = null,
            .control_available = null,
            .error_ = null,
            .remote_managers = null,
            .nodes = null,
            .managers = null,
            .cluster = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 9;
    }
}

/// User modifiable configuration for a service.
pub struct ServiceSpec {
    /// Name of the service.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    pub task_template: TaskSpec?;
    pub mode: ServiceSpecMode?;
    pub update_config: ServiceSpecUpdateConfig?;
    pub rollback_config: ServiceSpecRollbackConfig?;
    /// Specifies which networks the service should attach to.
    pub networks: ([]const NetworkAttachmentConfig)?;
    pub endpoint_spec: EndpointSpec?;

    pub static fn default(): ServiceSpec {
        return ServiceSpec{
            .name = null,
            .labels = null,
            .task_template = null,
            .mode = null,
            .update_config = null,
            .rollback_config = null,
            .networks = null,
            .endpoint_spec = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

pub struct Task {
    /// The ID of the task.
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    pub created_at: ([]const u8)?;
    pub updated_at: ([]const u8)?;
    /// Name of the task.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    pub spec: TaskSpec?;
    /// The ID of the service this task is part of.
    pub service_id: ([]const u8)?;
    pub slot: i64?;
    /// The ID of the node that this task is on.
    pub node_id: ([]const u8)?;
    pub assigned_generic_resources: ([]const u8)?;
    pub status: TaskStatus?;
    pub desired_state: TaskState?;
    /// If the Service this Task belongs to is a job-mode service, contains the JobIteration of the Service this Task was created for. Absent if the Task was created for a Replicated or Global Service.
    pub job_iteration: ObjectVersion?;

    pub static fn default(): Task {
        return Task{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .name = null,
            .labels = null,
            .spec = null,
            .service_id = null,
            .slot = null,
            .node_id = null,
            .assigned_generic_resources = null,
            .status = null,
            .desired_state = null,
            .job_iteration = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 14;
    }
}

pub struct SystemInfo {
    /// Unique identifier of the daemon.  <p><br /></p>  > **Note**: The format of the ID itself is not part of the API, and > should not be considered stable.
    pub id: ([]const u8)?;
    /// Total number of containers on the host.
    pub containers: i64?;
    /// Number of containers with status `\"running\"`.
    pub containers_running: i64?;
    /// Number of containers with status `\"paused\"`.
    pub containers_paused: i64?;
    /// Number of containers with status `\"stopped\"`.
    pub containers_stopped: i64?;
    /// Total number of images on the host.  Both _tagged_ and _untagged_ (dangling) images are counted.
    pub images: i64?;
    /// Name of the storage driver in use.
    pub driver: ([]const u8)?;
    /// Information specific to the storage driver, provided as \"label\" / \"value\" pairs.  This information is provided by the storage driver, and formatted in a way consistent with the output of `docker info` on the command line.  <p><br /></p>  > **Note**: The information returned in this field, including the > formatting of values and labels, should not be considered stable, > and may change without notice.
    pub driver_status: ([]const []const []const u8)?;
    /// Root directory of persistent Docker state.  Defaults to `/var/lib/docker` on Linux, and `C:\\ProgramData\\docker` on Windows.
    pub docker_root_dir: ([]const u8)?;
    pub plugins: PluginsInfo?;
    /// Indicates if the host has memory limit support enabled.
    pub memory_limit: bool?;
    /// Indicates if the host has memory swap limit support enabled.
    pub swap_limit: bool?;
    /// Indicates if the host has kernel memory limit support enabled.  <p><br /></p>  > **Deprecated**: This field is deprecated as the kernel 5.4 deprecated > `kmem.limit_in_bytes`.
    pub kernel_memory: bool?;
    /// Indicates if CPU CFS(Completely Fair Scheduler) period is supported by the host.
    pub cpu_cfs_period: bool?;
    /// Indicates if CPU CFS(Completely Fair Scheduler) quota is supported by the host.
    pub cpu_cfs_quota: bool?;
    /// Indicates if CPU Shares limiting is supported by the host.
    pub cpu_shares: bool?;
    /// Indicates if CPUsets (cpuset.cpus, cpuset.mems) are supported by the host.  See [cpuset(7)](https://www.kernel.org/doc/Documentation/cgroup-v1/cpusets.txt)
    pub cpu_set: bool?;
    /// Indicates if the host kernel has PID limit support enabled.
    pub pids_limit: bool?;
    /// Indicates if OOM killer disable is supported on the host.
    pub oom_kill_disable: bool?;
    /// Indicates IPv4 forwarding is enabled.
    pub ipv4_forwarding: bool?;
    /// Indicates if `bridge-nf-call-iptables` is available on the host.
    pub bridge_nf_iptables: bool?;
    /// Indicates if `bridge-nf-call-ip6tables` is available on the host.
    pub bridge_nf_ip6tables: bool?;
    /// Indicates if the daemon is running in debug-mode / with debug-level logging enabled.
    pub debug: bool?;
    /// The total number of file Descriptors in use by the daemon process.  This information is only returned if debug-mode is enabled.
    pub n_fd: i64?;
    /// The  number of goroutines that currently exist.  This information is only returned if debug-mode is enabled.
    pub n_goroutines: i64?;
    /// Current system-time in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub system_time: ([]const u8)?;
    /// The logging driver to use as a default for new containers.
    pub logging_driver: ([]const u8)?;
    /// The driver to use for managing cgroups.
    pub cgroup_driver: SystemInfoCgroupDriverEnum?;
    /// The version of the cgroup.
    pub cgroup_version: SystemInfoCgroupVersionEnum?;
    /// Number of event listeners subscribed.
    pub n_events_listener: i64?;
    /// Kernel version of the host.  On Linux, this information obtained from `uname`. On Windows this information is queried from the <kbd>HKEY_LOCAL_MACHINE\\\\SOFTWARE\\\\Microsoft\\\\Windows NT\\\\CurrentVersion\\\\</kbd> registry value, for example _\"10.0 14393 (14393.1198.amd64fre.rs1_release_sec.170427-1353)\"_.
    pub kernel_version: ([]const u8)?;
    /// Name of the host's operating system, for example: \"Ubuntu 16.04.2 LTS\" or \"Windows Server 2016 Datacenter\"
    pub operating_system: ([]const u8)?;
    /// Version of the host's operating system  <p><br /></p>  > **Note**: The information returned in this field, including its > very existence, and the formatting of values, should not be considered > stable, and may change without notice.
    pub os_version: ([]const u8)?;
    /// Generic type of the operating system of the host, as returned by the Go runtime (`GOOS`).  Currently returned values are \"linux\" and \"windows\". A full list of possible values can be found in the [Go documentation](https://golang.org/doc/install/source#environment).
    pub os_type: ([]const u8)?;
    /// Hardware architecture of the host, as returned by the Go runtime (`GOARCH`).  A full list of possible values can be found in the [Go documentation](https://golang.org/doc/install/source#environment).
    pub architecture: ([]const u8)?;
    /// The number of logical CPUs usable by the daemon.  The number of available CPUs is checked by querying the operating system when the daemon starts. Changes to operating system CPU allocation after the daemon is started are not reflected.
    pub ncpu: i64?;
    /// Total amount of physical memory available on the host, in bytes.
    pub mem_total: i64?;
    /// Address / URL of the index server that is used for image search, and as a default for user authentication for Docker Hub and Docker Cloud.
    pub index_server_address: ([]const u8)?;
    pub registry_config: RegistryServiceConfig?;
    pub generic_resources: ([]const u8)?;
    /// HTTP-proxy configured for the daemon. This value is obtained from the [`HTTP_PROXY`](https://www.gnu.org/software/wget/manual/html_node/Proxies.html) environment variable. Credentials ([user info component](https://tools.ietf.org/html/rfc3986#section-3.2.1)) in the proxy URL are masked in the API response.  Containers do not automatically inherit this configuration.
    pub http_proxy: ([]const u8)?;
    /// HTTPS-proxy configured for the daemon. This value is obtained from the [`HTTPS_PROXY`](https://www.gnu.org/software/wget/manual/html_node/Proxies.html) environment variable. Credentials ([user info component](https://tools.ietf.org/html/rfc3986#section-3.2.1)) in the proxy URL are masked in the API response.  Containers do not automatically inherit this configuration.
    pub https_proxy: ([]const u8)?;
    /// Comma-separated list of domain extensions for which no proxy should be used. This value is obtained from the [`NO_PROXY`](https://www.gnu.org/software/wget/manual/html_node/Proxies.html) environment variable.  Containers do not automatically inherit this configuration.
    pub no_proxy: ([]const u8)?;
    /// Hostname of the host.
    pub name: ([]const u8)?;
    /// User-defined labels (key/value metadata) as set on the daemon.  <p><br /></p>  > **Note**: When part of a Swarm, nodes can both have _daemon_ labels, > set through the daemon configuration, and _node_ labels, set from a > manager node in the Swarm. Node labels are not included in this > field. Node labels can be retrieved using the `/nodes/(id)` endpoint > on a manager node in the Swarm.
    pub labels: ([]const []const u8)?;
    /// Indicates if experimental features are enabled on the daemon.
    pub experimental_build: bool?;
    /// Version string of the daemon.  > **Note**: the [standalone Swarm API](https://docs.docker.com/swarm/swarm-api/) > returns the Swarm version instead of the daemon  version, for example > `swarm/1.2.8`.
    pub server_version: ([]const u8)?;
    /// URL of the distributed storage backend.   The storage backend is used for multihost networking (to store network and endpoint information) and by the node discovery mechanism.  <p><br /></p>  > **Deprecated**: This field is only propagated when using standalone Swarm > mode, and overlay networking using an external k/v store. Overlay > networks with Swarm mode enabled use the built-in raft store, and > this field will be empty.
    pub cluster_store: ([]const u8)?;
    /// The network endpoint that the Engine advertises for the purpose of node discovery. ClusterAdvertise is a `host:port` combination on which the daemon is reachable by other hosts.  <p><br /></p>  > **Deprecated**: This field is only propagated when using standalone Swarm > mode, and overlay networking using an external k/v store. Overlay > networks with Swarm mode enabled use the built-in raft store, and > this field will be empty.
    pub cluster_advertise: ([]const u8)?;
    /// List of [OCI compliant](https://github.com/opencontainers/runtime-spec) runtimes configured on the daemon. Keys hold the \"name\" used to reference the runtime.  The Docker daemon relies on an OCI compliant runtime (invoked via the `containerd` daemon) as its interface to the Linux kernel namespaces, cgroups, and SELinux.  The default runtime is `runc`, and automatically configured. Additional runtimes can be configured by the user and will be listed here.
    pub runtimes: ([]const KeyValue)?;
    /// Name of the default OCI runtime that is used when starting containers.  The default can be overridden per-container at create time.
    pub default_runtime: ([]const u8)?;
    pub swarm: SwarmInfo?;
    /// Indicates if live restore is enabled.  If enabled, containers are kept running when the daemon is shutdown or upon daemon start if running containers are detected.
    pub live_restore_enabled: bool?;
    /// Represents the isolation technology to use as a default for containers. The supported values are platform-specific.  If no isolation value is specified on daemon start, on Windows client, the default is `hyperv`, and on Windows server, the default is `process`.  This option is currently not used on other platforms.
    pub isolation: SystemInfoIsolationEnum?;
    /// Name and, optional, path of the `docker-init` binary.  If the path is omitted, the daemon searches the host's `$PATH` for the binary and uses the first result.
    pub init_binary: ([]const u8)?;
    pub containerd_commit: Commit?;
    pub runc_commit: Commit?;
    pub init_commit: Commit?;
    /// List of security features that are enabled on the daemon, such as apparmor, seccomp, SELinux, user-namespaces (userns), and rootless.  Additional configuration options for each security feature may be present, and are included as a comma-separated list of key/value pairs.
    pub security_options: ([]const []const u8)?;
    /// Reports a summary of the product license on the daemon.  If a commercial license has been applied to the daemon, information such as number of nodes, and expiration are included.
    pub product_license: ([]const u8)?;
    /// List of custom default address pools for local networks, which can be specified in the daemon.json file or dockerd option.  Example: a Base \"10.10.0.0/16\" with Size 24 will define the set of 256 10.10.[0-255].0/24 address pools.
    pub default_address_pools: ([]const SystemInfoDefaultAddressPools)?;
    /// List of warnings / informational messages about missing features, or issues related to the daemon configuration.  These messages can be printed by the client as information to the user.
    pub warnings: ([]const []const u8)?;

    pub static fn default(): SystemInfo {
        return SystemInfo{
            .id = null,
            .containers = null,
            .containers_running = null,
            .containers_paused = null,
            .containers_stopped = null,
            .images = null,
            .driver = null,
            .driver_status = null,
            .docker_root_dir = null,
            .plugins = null,
            .memory_limit = null,
            .swap_limit = null,
            .kernel_memory = null,
            .cpu_cfs_period = null,
            .cpu_cfs_quota = null,
            .cpu_shares = null,
            .cpu_set = null,
            .pids_limit = null,
            .oom_kill_disable = null,
            .ipv4_forwarding = null,
            .bridge_nf_iptables = null,
            .bridge_nf_ip6tables = null,
            .debug = null,
            .n_fd = null,
            .n_goroutines = null,
            .system_time = null,
            .logging_driver = null,
            .cgroup_driver = null,
            .cgroup_version = null,
            .n_events_listener = null,
            .kernel_version = null,
            .operating_system = null,
            .os_version = null,
            .os_type = null,
            .architecture = null,
            .ncpu = null,
            .mem_total = null,
            .index_server_address = null,
            .registry_config = null,
            .generic_resources = null,
            .http_proxy = null,
            .https_proxy = null,
            .no_proxy = null,
            .name = null,
            .labels = null,
            .experimental_build = null,
            .server_version = null,
            .cluster_store = null,
            .cluster_advertise = null,
            .runtimes = null,
            .default_runtime = null,
            .swarm = null,
            .live_restore_enabled = null,
            .isolation = null,
            .init_binary = null,
            .containerd_commit = null,
            .runc_commit = null,
            .init_commit = null,
            .security_options = null,
            .product_license = null,
            .default_address_pools = null,
            .warnings = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 62;
    }
}

pub struct Service {
    pub id: ([]const u8)?;
    pub version: ObjectVersion?;
    pub created_at: ([]const u8)?;
    pub updated_at: ([]const u8)?;
    pub spec: ServiceSpec?;
    pub endpoint: ServiceEndpoint?;
    pub update_status: ServiceUpdateStatus?;
    pub service_status: ServiceServiceStatus?;
    pub job_status: ServiceJobStatus?;

    pub static fn default(): Service {
        return Service{
            .id = null,
            .version = null,
            .created_at = null,
            .updated_at = null,
            .spec = null,
            .endpoint = null,
            .update_status = null,
            .service_status = null,
            .job_status = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 9;
    }
}

