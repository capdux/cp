// Docker Engine API v1.41 models — part 1 of 5
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");
import { KeyValue, FieldDescriptor } from "./common.cp";
import { EndpointPortConfigProtocolEnum, EndpointPortConfigPublishModeEnum } from "./enums.cp";

/// Address represents an IPv4 or IPv6 IP address.
pub struct Address {
    /// IP address.
    pub addr: ([]const u8)?;
    /// Mask length of the IP address.
    pub prefix_len: i64?;

    pub static fn default(): Address {
        return Address{
            .addr = null,
            .prefix_len = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct AuthConfig {
    pub username: ([]const u8)?;
    pub password: ([]const u8)?;
    pub email: ([]const u8)?;
    pub serveraddress: ([]const u8)?;

    pub static fn default(): AuthConfig {
        return AuthConfig{
            .username = null,
            .password = null,
            .email = null,
            .serveraddress = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// Describes a permission accepted by the user upon installing the plugin.
pub struct Body {
    pub name: ([]const u8)?;
    pub description: ([]const u8)?;
    pub value: ([]const []const u8)?;

    pub static fn default(): Body {
        return Body{
            .name = null,
            .description = null,
            .value = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct Body2 {
    /// Listen address used for inter-manager communication if the node gets promoted to manager, as well as determining the networking interface used for the VXLAN Tunnel Endpoint (VTEP).
    pub listen_addr: ([]const u8)?;
    /// Externally reachable address advertised to other nodes. This can either be an address/port combination in the form `192.168.1.1:4567`, or an interface followed by a port number, like `eth0:4567`. If the port number is omitted, the port number from the listen address is used. If `AdvertiseAddr` is not specified, it will be automatically detected when possible.
    pub advertise_addr: ([]const u8)?;
    /// Address or interface to use for data path traffic (format: `<ip|interface>`), for example,  `192.168.1.1`, or an interface, like `eth0`. If `DataPathAddr` is unspecified, the same addres as `AdvertiseAddr` is used.  The `DataPathAddr` specifies the address that global scope network drivers will publish towards other nodes in order to reach the containers running on this node. Using this parameter it is possible to separate the container data traffic from the management traffic of the cluster.
    pub data_path_addr: ([]const u8)?;
    /// Addresses of manager nodes already participating in the swarm.
    pub remote_addrs: ([]const []const u8)?;
    /// Secret token for joining this swarm.
    pub join_token: ([]const u8)?;

    pub static fn default(): Body2 {
        return Body2{
            .listen_addr = null,
            .advertise_addr = null,
            .data_path_addr = null,
            .remote_addrs = null,
            .join_token = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct Body3 {
    /// The swarm's unlock key.
    pub unlock_key: ([]const u8)?;

    pub static fn default(): Body3 {
        return Body3{
            .unlock_key = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct BuildCache {
    pub id: ([]const u8)?;
    pub parent: ([]const u8)?;
    pub typ: ([]const u8)?;
    pub description: ([]const u8)?;
    pub in_use: bool?;
    pub shared: bool?;
    /// Amount of disk space used by the build cache (in bytes).
    pub size: i64?;
    /// Date and time at which the build cache was created in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub created_at: ([]const u8)?;
    /// Date and time at which the build cache was last used in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub last_used_at: ([]const u8)?;
    pub usage_count: i64?;

    pub static fn default(): BuildCache {
        return BuildCache{
            .id = null,
            .parent = null,
            .typ = null,
            .description = null,
            .in_use = null,
            .shared = null,
            .size = null,
            .created_at = null,
            .last_used_at = null,
            .usage_count = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

pub struct BuildPruneResponse {
    pub caches_deleted: ([]const []const u8)?;
    /// Disk space reclaimed in bytes
    pub space_reclaimed: i64?;

    pub static fn default(): BuildPruneResponse {
        return BuildPruneResponse{
            .caches_deleted = null,
            .space_reclaimed = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Commit holds the Git-commit (SHA1) that a binary was built from, as reported in the version-string of external tools, such as `containerd`, or `runC`.
pub struct Commit {
    /// Actual commit ID of external tool.
    pub id: ([]const u8)?;
    /// Commit ID of external tool expected by dockerd as set at build time.
    pub expected: ([]const u8)?;

    pub static fn default(): Commit {
        return Commit{
            .id = null,
            .expected = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct Container1 {
    /// The ID or name of the container to disconnect from the network.
    pub container: ([]const u8)?;
    /// Force the container to disconnect from the network.
    pub force: bool?;

    pub static fn default(): Container1 {
        return Container1{
            .container = null,
            .force = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// change item in response to ContainerChanges operation
pub struct ContainerChangeResponseItem {
    /// Path to file that has changed
    pub path: []const u8;
    /// Kind of change
    pub kind: i64;

    pub static fn default(): ContainerChangeResponseItem {
        return ContainerChangeResponseItem{
            .path = "",
            .kind = 0,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// OK response to ContainerCreate operation
pub struct ContainerCreateResponse {
    /// The ID of the created container
    pub id: []const u8;
    /// Warnings encountered when creating the container
    pub warnings: []const []const u8;

    pub static fn default(): ContainerCreateResponse {
        return ContainerCreateResponse{
            .id = "",
            .warnings = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ContainerPruneResponse {
    /// Container IDs that were deleted
    pub containers_deleted: ([]const []const u8)?;
    /// Disk space reclaimed in bytes
    pub space_reclaimed: i64?;

    pub static fn default(): ContainerPruneResponse {
        return ContainerPruneResponse{
            .containers_deleted = null,
            .space_reclaimed = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ContainerSummaryInnerHostConfig {
    pub network_mode: ([]const u8)?;

    pub static fn default(): ContainerSummaryInnerHostConfig {
        return ContainerSummaryInnerHostConfig{
            .network_mode = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// A summary of the container's network settings
pub struct ContainerSummaryInnerNetworkSettings {
    pub networks: ([]const KeyValue)?;

    pub static fn default(): ContainerSummaryInnerNetworkSettings {
        return ContainerSummaryInnerNetworkSettings{
            .networks = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// OK response to ContainerTop operation
pub struct ContainerTopResponse {
    /// The ps column titles
    pub titles: ([]const []const u8)?;
    /// Each process running in the container, where each is process is an array of values corresponding to the titles.
    pub processes: ([]const []const []const u8)?;

    pub static fn default(): ContainerTopResponse {
        return ContainerTopResponse{
            .titles = null,
            .processes = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// OK response to ContainerUpdate operation
pub struct ContainerUpdateResponse {
    pub warnings: ([]const []const u8)?;

    pub static fn default(): ContainerUpdateResponse {
        return ContainerUpdateResponse{
            .warnings = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// container waiting error, if any
pub struct ContainerWaitResponseError {
    /// Details of an error
    pub message: ([]const u8)?;

    pub static fn default(): ContainerWaitResponseError {
        return ContainerWaitResponseError{
            .message = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// A device mapping between the host and container
pub struct DeviceMapping {
    pub path_on_host: ([]const u8)?;
    pub path_in_container: ([]const u8)?;
    pub cgroup_permissions: ([]const u8)?;

    pub static fn default(): DeviceMapping {
        return DeviceMapping{
            .path_on_host = null,
            .path_in_container = null,
            .cgroup_permissions = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// A request for devices to be sent to device drivers
pub struct DeviceRequest {
    pub driver: ([]const u8)?;
    pub count: i64?;
    pub device_ids: ([]const []const u8)?;
    /// A list of capabilities; an OR list of AND lists of capabilities.
    pub capabilities: ([]const []const []const u8)?;
    /// Driver-specific options, specified as a key/value pairs. These options are passed directly to the driver.
    pub options: ([]const KeyValue)?;

    pub static fn default(): DeviceRequest {
        return DeviceRequest{
            .driver = null,
            .count = null,
            .device_ids = null,
            .capabilities = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// A descriptor struct containing digest, media type, and size.
pub struct DistributionInspectResponseDescriptor {
    pub media_type: ([]const u8)?;
    pub size: i64?;
    pub digest: ([]const u8)?;
    pub ur_ls: ([]const []const u8)?;

    pub static fn default(): DistributionInspectResponseDescriptor {
        return DistributionInspectResponseDescriptor{
            .media_type = null,
            .size = null,
            .digest = null,
            .ur_ls = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct DistributionInspectResponsePlatforms {
    pub architecture: ([]const u8)?;
    pub os: ([]const u8)?;
    pub os_version: ([]const u8)?;
    pub os_features: ([]const []const u8)?;
    pub variant: ([]const u8)?;
    pub features: ([]const []const u8)?;

    pub static fn default(): DistributionInspectResponsePlatforms {
        return DistributionInspectResponsePlatforms{
            .architecture = null,
            .os = null,
            .os_version = null,
            .os_features = null,
            .variant = null,
            .features = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 6;
    }
}

/// Driver represents a driver (network, logging, secrets).
pub struct Driver {
    /// Name of the driver.
    pub name: []const u8;
    /// Key/value map of driver-specific options.
    pub options: ([]const KeyValue)?;

    pub static fn default(): Driver {
        return Driver{
            .name = "",
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// EndpointIPAMConfig represents an endpoint's IPAM configuration.
pub struct EndpointIpamConfig {
    pub ipv4_address: ([]const u8)?;
    pub ipv6_address: ([]const u8)?;
    pub link_local_i_ps: ([]const []const u8)?;

    pub static fn default(): EndpointIpamConfig {
        return EndpointIpamConfig{
            .ipv4_address = null,
            .ipv6_address = null,
            .link_local_i_ps = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct EndpointPortConfig {
    pub name: ([]const u8)?;
    pub protocol: EndpointPortConfigProtocolEnum?;
    /// The port inside the container.
    pub target_port: i64?;
    /// The port on the swarm hosts.
    pub published_port: i64?;
    /// The mode in which port is published.  <p><br /></p>  - \"ingress\" makes the target port accessible on every node,   regardless of whether there is a task for the service running on   that node or not. - \"host\" bypasses the routing mesh and publish the port directly on   the swarm node where that service is running.
    pub publish_mode: EndpointPortConfigPublishModeEnum?;

    pub static fn default(): EndpointPortConfig {
        return EndpointPortConfig{
            .name = null,
            .protocol = null,
            .target_port = null,
            .published_port = null,
            .publish_mode = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct EngineDescriptionPlugins {
    pub typ: ([]const u8)?;
    pub name: ([]const u8)?;

    pub static fn default(): EngineDescriptionPlugins {
        return EngineDescriptionPlugins{
            .typ = null,
            .name = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct ErrorDetail {
    pub code: i64?;
    pub message: ([]const u8)?;

    pub static fn default(): ErrorDetail {
        return ErrorDetail{
            .code = null,
            .message = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Represents an error.
pub struct ErrorResponse {
    /// The error message.
    pub message: []const u8;

    pub static fn default(): ErrorResponse {
        return ErrorResponse{
            .message = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct ExecConfig {
    /// Attach to `stdin` of the exec command.
    pub attach_stdin: bool?;
    /// Attach to `stdout` of the exec command.
    pub attach_stdout: bool?;
    /// Attach to `stderr` of the exec command.
    pub attach_stderr: bool?;
    /// Override the key sequence for detaching a container. Format is a single character `[a-Z]` or `ctrl-<value>` where `<value>` is one of: `a-z`, `@`, `^`, `[`, `,` or `_`.
    pub detach_keys: ([]const u8)?;
    /// Allocate a pseudo-TTY.
    pub tty: bool?;
    /// A list of environment variables in the form `[\"VAR=value\", ...]`.
    pub env: ([]const []const u8)?;
    /// Command to run, as a string or array of strings.
    pub cmd: ([]const []const u8)?;
    /// Runs the exec process with extended privileges.
    pub privileged: bool?;
    /// The user, and optionally, group to run the exec process inside the container. Format is one of: `user`, `user:group`, `uid`, or `uid:gid`.
    pub user: ([]const u8)?;
    /// The working directory for the exec process inside the container.
    pub working_dir: ([]const u8)?;

    pub static fn default(): ExecConfig {
        return ExecConfig{
            .attach_stdin = null,
            .attach_stdout = null,
            .attach_stderr = null,
            .detach_keys = null,
            .tty = null,
            .env = null,
            .cmd = null,
            .privileged = null,
            .user = null,
            .working_dir = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

pub struct ExecStartConfig {
    /// Detach from the command.
    pub detach: bool?;
    /// Allocate a pseudo-TTY.
    pub tty: bool?;

    pub static fn default(): ExecStartConfig {
        return ExecStartConfig{
            .detach = null,
            .tty = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct GenericResourcesInnerDiscreteResourceSpec {
    pub kind: ([]const u8)?;
    pub value: i64?;

    pub static fn default(): GenericResourcesInnerDiscreteResourceSpec {
        return GenericResourcesInnerDiscreteResourceSpec{
            .kind = null,
            .value = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct GenericResourcesInnerNamedResourceSpec {
    pub kind: ([]const u8)?;
    pub value: ([]const u8)?;

    pub static fn default(): GenericResourcesInnerNamedResourceSpec {
        return GenericResourcesInnerNamedResourceSpec{
            .kind = null,
            .value = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Information about a container's graph driver.
pub struct GraphDriverData {
    pub name: []const u8;
    pub data: []const KeyValue;

    pub static fn default(): GraphDriverData {
        return GraphDriverData{
            .name = "",
            .data = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// A test to perform to check that the container is healthy.
pub struct HealthConfig {
    /// The test to perform. Possible values are:  - `[]` inherit healthcheck from image or parent image - `[\"NONE\"]` disable healthcheck - `[\"CMD\", args...]` exec arguments directly - `[\"CMD-SHELL\", command]` run command with system's default shell
    pub test_: ([]const []const u8)?;
    /// The time to wait between checks in nanoseconds. It should be 0 or at least 1000000 (1 ms). 0 means inherit.
    pub interval: i64?;
    /// The time to wait before considering the check to have hung. It should be 0 or at least 1000000 (1 ms). 0 means inherit.
    pub timeout: i64?;
    /// The number of consecutive failures needed to consider a container as unhealthy. 0 means inherit.
    pub retries: i64?;
    /// Start period for the container to initialize before starting health-retries countdown in nanoseconds. It should be 0 or at least 1000000 (1 ms). 0 means inherit.
    pub start_period: i64?;

    pub static fn default(): HealthConfig {
        return HealthConfig{
            .test_ = null,
            .interval = null,
            .timeout = null,
            .retries = null,
            .start_period = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

/// HealthcheckResult stores information about a single run of a healthcheck probe
pub struct HealthcheckResult {
    /// Date and time at which this check started in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub start: ([]const u8)?;
    /// Date and time at which this check ended in [RFC 3339](https://www.ietf.org/rfc/rfc3339.txt) format with nano-seconds.
    pub end: ([]const u8)?;
    /// ExitCode meanings:  - `0` healthy - `1` unhealthy - `2` reserved (considered unhealthy) - other values: error running probe
    pub exit_code: i64?;
    /// Output from last check
    pub output: ([]const u8)?;

    pub static fn default(): HealthcheckResult {
        return HealthcheckResult{
            .start = null,
            .end = null,
            .exit_code = null,
            .output = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// individual image layer information in response to ImageHistory operation
pub struct HistoryResponseItem {
    pub id: []const u8;
    pub created: i64;
    pub created_by: []const u8;
    pub tags: []const []const u8;
    pub size: i64;
    pub comment: []const u8;

    pub static fn default(): HistoryResponseItem {
        return HistoryResponseItem{
            .id = "",
            .created = 0,
            .created_by = "",
            .tags = &.{},
            .size = 0,
            .comment = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 6;
    }
}

/// The logging configuration for this container
pub struct HostConfigLogConfig {
    pub typ: ([]const u8)?;
    pub config: ([]const KeyValue)?;

    pub static fn default(): HostConfigLogConfig {
        return HostConfigLogConfig{
            .typ = null,
            .config = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Response to an API call that returns just an Id
pub struct IdResponse {
    /// The id of the newly created object.
    pub id: []const u8;

    pub static fn default(): IdResponse {
        return IdResponse{
            .id = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

