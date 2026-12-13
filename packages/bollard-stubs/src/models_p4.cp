// Docker Engine API v1.41 models — part 4 of 5
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");
import { KeyValue, FieldDescriptor } from "./common.cp";
import { EndpointSpecModeEnum, HealthStatusEnum, PluginConfigInterfaceProtocolSchemeEnum } from "./enums.cp";
import { Address, Body, ContainerWaitResponseError, DistributionInspectResponseDescriptor, DistributionInspectResponsePlatforms, Driver, EndpointIpamConfig, EndpointPortConfig, EngineDescriptionPlugins, ErrorDetail, ErrorResponse, GenericResourcesInnerDiscreteResourceSpec, GenericResourcesInnerNamedResourceSpec, HealthConfig, HealthcheckResult } from "./models_p1.cp";
import { ImageDeleteResponseItem, ImageId, Ipam, Limit, MountVolumeOptionsDriverConfig, ObjectVersion, PluginDevice, PluginInterfaceType, PluginMount } from "./models_p2.cp";
import { ProcessConfig, ProgressDetail, ResourceObject, ServiceSpecModeReplicated, ServiceSpecModeReplicatedJob, SwarmSpecCaConfigExternalCAs, SwarmSpecTaskDefaultsLogDriver, SystemEventsResponseActor } from "./models_p3.cp";

pub struct TaskStatusContainerStatus {
    pub container_id: ([]const u8)?;
    pub pid: i64?;
    pub exit_code: i64?;

    pub static fn default(): TaskStatusContainerStatus {
        return TaskStatusContainerStatus{
            .container_id = null,
            .pid = null,
            .exit_code = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct ThrottleDevice {
    /// Device path
    pub path: ([]const u8)?;
    /// Rate
    pub rate: i64?;

    pub static fn default(): ThrottleDevice {
        return ThrottleDevice{
            .path = null,
            .rate = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Information about the issuer of leaf TLS certificates and the trusted root CA certificate.
pub struct TlsInfo {
    /// The root CA certificate(s) that are used to validate leaf TLS certificates.
    pub trust_root: ([]const u8)?;
    /// The base64-url-safe-encoded raw subject bytes of the issuer.
    pub cert_issuer_subject: ([]const u8)?;
    /// The base64-url-safe-encoded raw public key bytes of the issuer.
    pub cert_issuer_public_key: ([]const u8)?;

    pub static fn default(): TlsInfo {
        return TlsInfo{
            .trust_root = null,
            .cert_issuer_subject = null,
            .cert_issuer_public_key = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct UnlockKeyResponse {
    /// The swarm's unlock key.
    pub unlock_key: ([]const u8)?;

    pub static fn default(): UnlockKeyResponse {
        return UnlockKeyResponse{
            .unlock_key = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Volume configuration
pub struct VolumeConfig {
    /// The new volume's name. If not specified, Docker generates a name.
    pub name: ([]const u8)?;
    /// Name of the volume driver to use.
    pub driver: ([]const u8)?;
    /// A mapping of driver options and values. These options are passed directly to the driver and are driver specific.
    pub driver_opts: ([]const KeyValue)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;

    pub static fn default(): VolumeConfig {
        return VolumeConfig{
            .name = null,
            .driver = null,
            .driver_opts = null,
            .labels = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct VolumePruneResponse {
    /// Volumes that were deleted
    pub volumes_deleted: ([]const []const u8)?;
    /// Disk space reclaimed in bytes
    pub space_reclaimed: i64?;

    pub static fn default(): VolumePruneResponse {
        return VolumePruneResponse{
            .volumes_deleted = null,
            .space_reclaimed = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Usage details about the volume. This information is used by the `GET /system/df` endpoint, and omitted in other endpoints.
pub struct VolumeUsageData {
    /// Amount of disk space used by the volume (in bytes). This information is only available for volumes created with the `\"local\"` volume driver. For volumes created with other volume drivers, this field is set to `-1` (\"not available\")
    pub size: i64;
    /// The number of containers referencing this volume. This field is set to `-1` if the reference-count is not available.
    pub ref_count: i64;

    pub static fn default(): VolumeUsageData {
        return VolumeUsageData{
            .size = 0,
            .ref_count = 0,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// NetworkSettings exposes the network settings in the API
pub struct NetworkSettings {
    /// Name of the network'a bridge (for example, `docker0`).
    pub bridge: ([]const u8)?;
    /// SandboxID uniquely represents a container's network stack.
    pub sandbox_id: ([]const u8)?;
    /// Indicates if hairpin NAT should be enabled on the virtual interface.
    pub hairpin_mode: bool?;
    /// IPv6 unicast address using the link-local prefix.
    pub link_local_ipv6_address: ([]const u8)?;
    /// Prefix length of the IPv6 unicast address.
    pub link_local_ipv6_prefix_len: i64?;
    pub ports: ([]const u8)?;
    /// SandboxKey identifies the sandbox
    pub sandbox_key: ([]const u8)?;
    /// 
    pub secondary_ip_addresses: ([]const Address)?;
    /// 
    pub secondary_ipv6_addresses: ([]const Address)?;
    /// EndpointID uniquely represents a service endpoint in a Sandbox.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub endpoint_id: ([]const u8)?;
    /// Gateway address for the default \"bridge\" network.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub gateway: ([]const u8)?;
    /// Global IPv6 address for the default \"bridge\" network.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub global_ipv6_address: ([]const u8)?;
    /// Mask length of the global IPv6 address.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub global_ipv6_prefix_len: i64?;
    /// IPv4 address for the default \"bridge\" network.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub ip_address: ([]const u8)?;
    /// Mask length of the IPv4 address.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub ip_prefix_len: i64?;
    /// IPv6 gateway address for this network.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub ipv6_gateway: ([]const u8)?;
    /// MAC address for the container on the default \"bridge\" network.  <p><br /></p>  > **Deprecated**: This field is only propagated when attached to the > default \"bridge\" network. Use the information from the \"bridge\" > network inside the `Networks` map instead, which contains the same > information. This field was deprecated in Docker 1.9 and is scheduled > to be removed in Docker 17.12.0
    pub mac_address: ([]const u8)?;
    /// Information about all networks that the container is connected to.
    pub networks: ([]const KeyValue)?;

    pub static fn default(): NetworkSettings {
        return NetworkSettings{
            .bridge = null,
            .sandbox_id = null,
            .hairpin_mode = null,
            .link_local_ipv6_address = null,
            .link_local_ipv6_prefix_len = null,
            .ports = null,
            .sandbox_key = null,
            .secondary_ip_addresses = null,
            .secondary_ipv6_addresses = null,
            .endpoint_id = null,
            .gateway = null,
            .global_ipv6_address = null,
            .global_ipv6_prefix_len = null,
            .ip_address = null,
            .ip_prefix_len = null,
            .ipv6_gateway = null,
            .mac_address = null,
            .networks = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 18;
    }
}

/// Plugin spec for the service.  *(Experimental release only.)*  <p><br /></p>  > **Note**: ContainerSpec, NetworkAttachmentSpec, and PluginSpec are > mutually exclusive. PluginSpec is only used when the Runtime field > is set to `plugin`. NetworkAttachmentSpec is used when the Runtime > field is set to `attachment`.
pub struct TaskSpecPluginSpec {
    /// The name or 'alias' to use for the plugin.
    pub name: ([]const u8)?;
    /// The plugin image reference to use.
    pub remote: ([]const u8)?;
    /// Disable the plugin once scheduled.
    pub disabled: bool?;
    pub plugin_privilege: ([]const Body)?;

    pub static fn default(): TaskSpecPluginSpec {
        return TaskSpecPluginSpec{
            .name = null,
            .remote = null,
            .disabled = null,
            .plugin_privilege = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// OK response to ContainerWait operation
pub struct ContainerWaitResponse {
    /// Exit code of the container
    pub status_code: i64;
    pub error_: ContainerWaitResponseError?;

    pub static fn default(): ContainerWaitResponse {
        return ContainerWaitResponse{
            .status_code = 0,
            .error_ = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct DistributionInspectResponse {
    pub descriptor: DistributionInspectResponseDescriptor;
    /// An array containing all platforms supported by the image.
    pub platforms: []const DistributionInspectResponsePlatforms;

    pub static fn default(): DistributionInspectResponse {
        return DistributionInspectResponse{
            .descriptor = DistributionInspectResponseDescriptor.default(),
            .platforms = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ConfigSpec {
    /// User-defined name of the config.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    /// Base64-url-safe-encoded ([RFC 4648](https://tools.ietf.org/html/rfc4648#section-5)) config data.
    pub data: ([]const u8)?;
    /// Templating driver, if applicable  Templating controls whether and how to evaluate the config payload as a template. If no driver is set, no templating is used.
    pub templating: Driver?;

    pub static fn default(): ConfigSpec {
        return ConfigSpec{
            .name = null,
            .labels = null,
            .data = null,
            .templating = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct SecretSpec {
    /// User-defined name of the secret.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    /// Base64-url-safe-encoded ([RFC 4648](https://tools.ietf.org/html/rfc4648#section-5)) data to store as secret.  This field is only used to _create_ a secret, and is not returned by other endpoints.
    pub data: ([]const u8)?;
    /// Name of the secrets driver used to fetch the secret's value from an external secret store.
    pub driver: Driver?;
    /// Templating driver, if applicable  Templating controls whether and how to evaluate the config payload as a template. If no driver is set, no templating is used.
    pub templating: Driver?;

    pub static fn default(): SecretSpec {
        return SecretSpec{
            .name = null,
            .labels = null,
            .data = null,
            .driver = null,
            .templating = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// Configuration for a network endpoint.
pub struct EndpointSettings {
    pub ipam_config: EndpointIpamConfig?;
    pub links: ([]const []const u8)?;
    pub aliases: ([]const []const u8)?;
    /// Unique ID of the network.
    pub network_id: ([]const u8)?;
    /// Unique ID for the service endpoint in a Sandbox.
    pub endpoint_id: ([]const u8)?;
    /// Gateway address for this network.
    pub gateway: ([]const u8)?;
    /// IPv4 address.
    pub ip_address: ([]const u8)?;
    /// Mask length of the IPv4 address.
    pub ip_prefix_len: i64?;
    /// IPv6 gateway address.
    pub ipv6_gateway: ([]const u8)?;
    /// Global IPv6 address.
    pub global_ipv6_address: ([]const u8)?;
    /// Mask length of the global IPv6 address.
    pub global_ipv6_prefix_len: i64?;
    /// MAC address for the endpoint on this network.
    pub mac_address: ([]const u8)?;
    /// DriverOpts is a mapping of driver options and values. These options are passed directly to the driver and are driver specific.
    pub driver_opts: ([]const KeyValue)?;

    pub static fn default(): EndpointSettings {
        return EndpointSettings{
            .ipam_config = null,
            .links = null,
            .aliases = null,
            .network_id = null,
            .endpoint_id = null,
            .gateway = null,
            .ip_address = null,
            .ip_prefix_len = null,
            .ipv6_gateway = null,
            .global_ipv6_address = null,
            .global_ipv6_prefix_len = null,
            .mac_address = null,
            .driver_opts = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 13;
    }
}

/// Properties that can be configured to access and load balance a service.
pub struct EndpointSpec {
    /// The mode of resolution to use for internal load balancing between tasks.
    pub mode: EndpointSpecModeEnum?;
    /// List of exposed ports that this service is accessible on from the outside. Ports can only be provided if `vip` resolution mode is used.
    pub ports: ([]const EndpointPortConfig)?;

    pub static fn default(): EndpointSpec {
        return EndpointSpec{
            .mode = null,
            .ports = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// EngineDescription provides information about an engine.
pub struct EngineDescription {
    pub engine_version: ([]const u8)?;
    pub labels: ([]const KeyValue)?;
    pub plugins: ([]const EngineDescriptionPlugins)?;

    pub static fn default(): EngineDescription {
        return EngineDescription{
            .engine_version = null,
            .labels = null,
            .plugins = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct InlineResponse400 {
    pub error_response: ErrorResponse?;
    /// The error message. Either \"must specify path parameter\" (path cannot be empty) or \"not a directory\" (path was asserted to be a directory but exists as a file).
    pub message: ([]const u8)?;

    pub static fn default(): InlineResponse400 {
        return InlineResponse400{
            .error_response = null,
            .message = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct GenericResourcesInner {
    pub named_resource_spec: GenericResourcesInnerNamedResourceSpec?;
    pub discrete_resource_spec: GenericResourcesInnerDiscreteResourceSpec?;

    pub static fn default(): GenericResourcesInner {
        return GenericResourcesInner{
            .named_resource_spec = null,
            .discrete_resource_spec = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Configuration for a container that is portable between hosts
pub struct ContainerConfig {
    /// The hostname to use for the container, as a valid RFC 1123 hostname.
    pub hostname: ([]const u8)?;
    /// The domain name to use for the container.
    pub domainname: ([]const u8)?;
    /// The user that commands are run as inside the container.
    pub user: ([]const u8)?;
    /// Whether to attach to `stdin`.
    pub attach_stdin: bool?;
    /// Whether to attach to `stdout`.
    pub attach_stdout: bool?;
    /// Whether to attach to `stderr`.
    pub attach_stderr: bool?;
    /// An object mapping ports to an empty object in the form:  `{\"<port>/<tcp|udp|sctp>\": {}}`
    pub exposed_ports: ([]const KeyValue)?;
    /// Attach standard streams to a TTY, including `stdin` if it is not closed.
    pub tty: bool?;
    /// Open `stdin`
    pub open_stdin: bool?;
    /// Close `stdin` after one attached client disconnects
    pub stdin_once: bool?;
    /// A list of environment variables to set inside the container in the form `[\"VAR=value\", ...]`. A variable without `=` is removed from the environment, rather than to have an empty value.
    pub env: ([]const []const u8)?;
    /// Command to run specified as a string or an array of strings.
    pub cmd: ([]const []const u8)?;
    pub healthcheck: HealthConfig?;
    /// Command is already escaped (Windows only)
    pub args_escaped: bool?;
    /// The name of the image to use when creating the container/
    pub image: ([]const u8)?;
    /// An object mapping mount point paths inside the container to empty objects.
    pub volumes: ([]const KeyValue)?;
    /// The working directory for commands to run in.
    pub working_dir: ([]const u8)?;
    /// The entry point for the container as a string or an array of strings.  If the array consists of exactly one empty string (`[\"\"]`) then the entry point is reset to system default (i.e., the entry point used by docker when there is no `ENTRYPOINT` instruction in the `Dockerfile`).
    pub entrypoint: ([]const []const u8)?;
    /// Disable networking for the container.
    pub network_disabled: bool?;
    /// MAC address of the container.
    pub mac_address: ([]const u8)?;
    /// `ONBUILD` metadata that were defined in the image's `Dockerfile`.
    pub on_build: ([]const []const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    /// Signal to stop a container as a string or unsigned integer.
    pub stop_signal: ([]const u8)?;
    /// Timeout to stop a container in seconds.
    pub stop_timeout: i64?;
    /// Shell for when `RUN`, `CMD`, and `ENTRYPOINT` uses a shell.
    pub shell: ([]const []const u8)?;

    pub static fn default(): ContainerConfig {
        return ContainerConfig{
            .hostname = null,
            .domainname = null,
            .user = null,
            .attach_stdin = null,
            .attach_stdout = null,
            .attach_stderr = null,
            .exposed_ports = null,
            .tty = null,
            .open_stdin = null,
            .stdin_once = null,
            .env = null,
            .cmd = null,
            .healthcheck = null,
            .args_escaped = null,
            .image = null,
            .volumes = null,
            .working_dir = null,
            .entrypoint = null,
            .network_disabled = null,
            .mac_address = null,
            .on_build = null,
            .labels = null,
            .stop_signal = null,
            .stop_timeout = null,
            .shell = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 25;
    }
}

/// Health stores information about the container's healthcheck results.
pub struct Health {
    /// Status is one of `none`, `starting`, `healthy` or `unhealthy`  - \"none\"      Indicates there is no healthcheck - \"starting\"  Starting indicates that the container is not yet ready - \"healthy\"   Healthy indicates that the container is running correctly - \"unhealthy\" Unhealthy indicates that the container has a problem
    pub status: HealthStatusEnum?;
    /// FailingStreak is the number of consecutive failures
    pub failing_streak: i64?;
    /// Log contains the last few results (oldest first)
    pub log: ([]const HealthcheckResult)?;

    pub static fn default(): Health {
        return Health{
            .status = null,
            .failing_streak = null,
            .log = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct ImagePruneResponse {
    /// Images that were deleted
    pub images_deleted: ([]const ImageDeleteResponseItem)?;
    /// Disk space reclaimed in bytes
    pub space_reclaimed: i64?;

    pub static fn default(): ImagePruneResponse {
        return ImagePruneResponse{
            .images_deleted = null,
            .space_reclaimed = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct Network {
    pub name: ([]const u8)?;
    pub id: ([]const u8)?;
    pub created: ([]const u8)?;
    pub scope: ([]const u8)?;
    pub driver: ([]const u8)?;
    pub enable_ipv6: bool?;
    pub ipam: Ipam?;
    pub internal: bool?;
    pub attachable: bool?;
    pub ingress: bool?;
    pub containers: ([]const KeyValue)?;
    pub options: ([]const KeyValue)?;
    pub labels: ([]const KeyValue)?;

    pub static fn default(): Network {
        return Network{
            .name = null,
            .id = null,
            .created = null,
            .scope = null,
            .driver = null,
            .enable_ipv6 = null,
            .ipam = null,
            .internal = null,
            .attachable = null,
            .ingress = null,
            .containers = null,
            .options = null,
            .labels = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 13;
    }
}

pub struct NetworkConfig {
    /// The network's name.
    pub name: []const u8;
    /// Check for networks with duplicate names. Since Network is primarily keyed based on a random ID and not on the name, and network name is strictly a user-friendly alias to the network which is uniquely identified using ID, there is no guaranteed way to check for duplicates. CheckDuplicate is there to provide a best effort checking of any networks which has the same name but it is not guaranteed to catch all name collisions.
    pub check_duplicate: bool?;
    /// Name of the network driver plugin to use.
    pub driver: ([]const u8)?;
    /// Restrict external access to the network.
    pub internal: bool?;
    /// Globally scoped network is manually attachable by regular containers from workers in swarm mode.
    pub attachable: bool?;
    /// Ingress network is the network which provides the routing-mesh in swarm mode.
    pub ingress: bool?;
    /// Optional custom IP scheme for the network.
    pub ipam: Ipam?;
    /// Enable IPv6 on the network.
    pub enable_ipv6: bool?;
    /// Network specific options to be used by the drivers.
    pub options: ([]const KeyValue)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;

    pub static fn default(): NetworkConfig {
        return NetworkConfig{
            .name = "",
            .check_duplicate = null,
            .driver = null,
            .internal = null,
            .attachable = null,
            .ingress = null,
            .ipam = null,
            .enable_ipv6 = null,
            .options = null,
            .labels = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

/// Optional configuration for the `volume` type.
pub struct MountVolumeOptions {
    /// Populate volume with data from the target.
    pub no_copy: bool?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    pub driver_config: MountVolumeOptionsDriverConfig?;

    pub static fn default(): MountVolumeOptions {
        return MountVolumeOptions{
            .no_copy = null,
            .labels = null,
            .driver_config = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// The status of the service when it is in one of ReplicatedJob or GlobalJob modes. Absent on Replicated and Global mode services. The JobIteration is an ObjectVersion, but unlike the Service's version, does not need to be sent with an update request.
pub struct ServiceJobStatus {
    /// JobIteration is a value increased each time a Job is executed, successfully or otherwise. \"Executed\", in this case, means the job as a whole has been started, not that an individual Task has been launched. A job is \"Executed\" when its ServiceSpec is updated. JobIteration can be used to disambiguate Tasks belonging to different executions of a job.  Though JobIteration will increase with each subsequent execution, it may not necessarily increase by 1, and so JobIteration should not be used to
    pub job_iteration: ObjectVersion?;
    /// The last time, as observed by the server, that this job was started.
    pub last_execution: ([]const u8)?;

    pub static fn default(): ServiceJobStatus {
        return ServiceJobStatus{
            .job_iteration = null,
            .last_execution = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct PluginConfigLinux {
    pub capabilities: []const []const u8;
    pub allow_all_devices: bool;
    pub devices: []const PluginDevice;

    pub static fn default(): PluginConfigLinux {
        return PluginConfigLinux{
            .capabilities = &.{},
            .allow_all_devices = false,
            .devices = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// The interface between Docker and the plugin
pub struct PluginConfigInterface {
    pub types: []const PluginInterfaceType;
    pub socket: []const u8;
    /// Protocol to use for clients connecting to the plugin.
    pub protocol_scheme: PluginConfigInterfaceProtocolSchemeEnum?;

    pub static fn default(): PluginConfigInterface {
        return PluginConfigInterface{
            .types = &.{},
            .socket = "",
            .protocol_scheme = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// Settings that can be modified by users.
pub struct PluginSettings {
    pub mounts: []const PluginMount;
    pub env: []const []const u8;
    pub args: []const []const u8;
    pub devices: []const PluginDevice;

    pub static fn default(): PluginSettings {
        return PluginSettings{
            .mounts = &.{},
            .env = &.{},
            .args = &.{},
            .devices = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct ExecInspectResponse {
    pub can_remove: bool?;
    pub detach_keys: ([]const u8)?;
    pub id: ([]const u8)?;
    pub running: bool?;
    pub exit_code: i64?;
    pub process_config: ProcessConfig?;
    pub open_stdin: bool?;
    pub open_stderr: bool?;
    pub open_stdout: bool?;
    pub container_id: ([]const u8)?;
    /// The system process ID for the exec process.
    pub pid: i64?;

    pub static fn default(): ExecInspectResponse {
        return ExecInspectResponse{
            .can_remove = null,
            .detach_keys = null,
            .id = null,
            .running = null,
            .exit_code = null,
            .process_config = null,
            .open_stdin = null,
            .open_stderr = null,
            .open_stdout = null,
            .container_id = null,
            .pid = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 11;
    }
}

pub struct BuildInfo {
    pub id: ([]const u8)?;
    pub stream: ([]const u8)?;
    pub error_: ([]const u8)?;
    pub error_detail: ErrorDetail?;
    pub status: ([]const u8)?;
    pub progress: ([]const u8)?;
    pub progress_detail: ProgressDetail?;
    pub aux: ImageId?;

    pub static fn default(): BuildInfo {
        return BuildInfo{
            .id = null,
            .stream = null,
            .error_ = null,
            .error_detail = null,
            .status = null,
            .progress = null,
            .progress_detail = null,
            .aux = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

pub struct CreateImageInfo {
    pub id: ([]const u8)?;
    pub error_: ([]const u8)?;
    pub status: ([]const u8)?;
    pub progress: ([]const u8)?;
    pub progress_detail: ProgressDetail?;

    pub static fn default(): CreateImageInfo {
        return CreateImageInfo{
            .id = null,
            .error_ = null,
            .status = null,
            .progress = null,
            .progress_detail = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct PushImageInfo {
    pub error_: ([]const u8)?;
    pub status: ([]const u8)?;
    pub progress: ([]const u8)?;
    pub progress_detail: ProgressDetail?;

    pub static fn default(): PushImageInfo {
        return PushImageInfo{
            .error_ = null,
            .status = null,
            .progress = null,
            .progress_detail = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// Resource requirements which apply to each individual container created as part of the service.
pub struct TaskSpecResources {
    /// Define resources limits.
    pub limits: Limit?;
    /// Define resources reservation.
    pub reservation: ResourceObject?;

    pub static fn default(): TaskSpecResources {
        return TaskSpecResources{
            .limits = null,
            .reservation = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Scheduling mode for the service.
pub struct ServiceSpecMode {
    pub replicated: ServiceSpecModeReplicated?;
    pub global: ([]const KeyValue)?;
    pub replicated_job: ServiceSpecModeReplicatedJob?;
    /// The mode used for services which run a task to the completed state on each valid node.
    pub global_job: ([]const KeyValue)?;

    pub static fn default(): ServiceSpecMode {
        return ServiceSpecMode{
            .replicated = null,
            .global = null,
            .replicated_job = null,
            .global_job = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// CA configuration.
pub struct SwarmSpecCaConfig {
    /// The duration node certificates are issued for.
    pub node_cert_expiry: i64?;
    /// Configuration for forwarding signing requests to an external certificate authority.
    pub external_cas: ([]const SwarmSpecCaConfigExternalCAs)?;
    /// The desired signing CA certificate for all swarm node TLS leaf certificates, in PEM format.
    pub signing_ca_cert: ([]const u8)?;
    /// The desired signing CA key for all swarm node TLS leaf certificates, in PEM format.
    pub signing_ca_key: ([]const u8)?;
    /// An integer whose purpose is to force swarm to generate a new signing CA certificate and key, if none have been specified in `SigningCACert` and `SigningCAKey`
    pub force_rotate: u64?;

    pub static fn default(): SwarmSpecCaConfig {
        return SwarmSpecCaConfig{
            .node_cert_expiry = null,
            .external_cas = null,
            .signing_ca_cert = null,
            .signing_ca_key = null,
            .force_rotate = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// Defaults for creating tasks in this cluster.
pub struct SwarmSpecTaskDefaults {
    pub log_driver: SwarmSpecTaskDefaultsLogDriver?;

    pub static fn default(): SwarmSpecTaskDefaults {
        return SwarmSpecTaskDefaults{
            .log_driver = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct SystemEventsResponse {
    /// The type of object emitting the event
    pub typ: ([]const u8)?;
    /// The type of event
    pub action: ([]const u8)?;
    pub actor_: SystemEventsResponseActor?;
    /// Timestamp of event
    pub time: i64?;
    /// Timestamp of event, with nanosecond accuracy
    pub time_nano: i64?;

    pub static fn default(): SystemEventsResponse {
        return SystemEventsResponse{
            .typ = null,
            .action = null,
            .actor_ = null,
            .time = null,
            .time_nano = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

