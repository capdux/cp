// Docker Engine API v1.41 models — part 2 of 5
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");
import { KeyValue, FieldDescriptor } from "./common.cp";
import { MountBindOptionsPropagationEnum, NodeSpecAvailabilityEnum, NodeSpecRoleEnum, NodeState, PortTypeEnum, Reachability } from "./enums.cp";

pub struct ImageDeleteResponseItem {
    /// The image ID of an image that was untagged
    pub untagged: ([]const u8)?;
    /// The image ID of an image that was deleted
    pub deleted: ([]const u8)?;

    pub static fn default(): ImageDeleteResponseItem {
        return ImageDeleteResponseItem{
            .untagged = null,
            .deleted = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Image ID or Digest
pub struct ImageId {
    pub id: ([]const u8)?;

    pub static fn default(): ImageId {
        return ImageId{
            .id = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct ImageMetadata {
    pub last_tag_time: ([]const u8)?;

    pub static fn default(): ImageMetadata {
        return ImageMetadata{
            .last_tag_time = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct ImageRootFs {
    pub typ: []const u8;
    pub layers: ([]const []const u8)?;
    pub base_layer: ([]const u8)?;

    pub static fn default(): ImageRootFs {
        return ImageRootFs{
            .typ = "",
            .layers = null,
            .base_layer = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct ImageSearchResponseItem {
    pub description: ([]const u8)?;
    pub is_official: bool?;
    pub is_automated: bool?;
    pub name: ([]const u8)?;
    pub star_count: i64?;

    pub static fn default(): ImageSearchResponseItem {
        return ImageSearchResponseItem{
            .description = null,
            .is_official = null,
            .is_automated = null,
            .name = null,
            .star_count = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct ImageSummary {
    pub id: []const u8;
    pub parent_id: []const u8;
    pub repo_tags: []const []const u8;
    pub repo_digests: []const []const u8;
    pub created: i64;
    pub size: i64;
    pub shared_size: i64;
    pub virtual_size: i64;
    pub labels: []const KeyValue;
    pub containers: i64;

    pub static fn default(): ImageSummary {
        return ImageSummary{
            .id = "",
            .parent_id = "",
            .repo_tags = &.{},
            .repo_digests = &.{},
            .created = 0,
            .size = 0,
            .shared_size = 0,
            .virtual_size = 0,
            .labels = &.{},
            .containers = 0,
        };
    }

    pub static fn fieldCount(): usize {
        return 10;
    }
}

/// IndexInfo contains information about a registry.
pub struct IndexInfo {
    /// Name of the registry, such as \"docker.io\".
    pub name: ([]const u8)?;
    /// List of mirrors, expressed as URIs.
    pub mirrors: ([]const []const u8)?;
    /// Indicates if the registry is part of the list of insecure registries.  If `false`, the registry is insecure. Insecure registries accept un-encrypted (HTTP) and/or untrusted (HTTPS with certificates from unknown CAs) communication.  > **Warning**: Insecure registries can be useful when running a local > registry. However, because its use creates security vulnerabilities > it should ONLY be enabled for testing purposes. For increased > security, users should add their CA to their system's list of > trusted CAs instead of enabling this option.
    pub secure: bool?;
    /// Indicates whether this is an official registry (i.e., Docker Hub / docker.io)
    pub official: bool?;

    pub static fn default(): IndexInfo {
        return IndexInfo{
            .name = null,
            .mirrors = null,
            .secure = null,
            .official = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct Ipam {
    /// Name of the IPAM driver to use.
    pub driver: ([]const u8)?;
    /// List of IPAM configuration options, specified as a map:  ``` {\"Subnet\": <CIDR>, \"IPRange\": <CIDR>, \"Gateway\": <IP address>, \"AuxAddress\": <device_name:IP address>} ```
    pub config: ([]const []const KeyValue)?;
    /// Driver-specific options, specified as a map.
    pub options: ([]const KeyValue)?;

    pub static fn default(): Ipam {
        return Ipam{
            .driver = null,
            .config = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// JoinTokens contains the tokens workers and managers need to join the swarm.
pub struct JoinTokens {
    /// The token workers can use to join the swarm.
    pub worker: ([]const u8)?;
    /// The token managers can use to join the swarm.
    pub manager: ([]const u8)?;

    pub static fn default(): JoinTokens {
        return JoinTokens{
            .worker = null,
            .manager = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// An object describing a limit on resources which can be requested by a task.
pub struct Limit {
    pub nano_cp_us: i64?;
    pub memory_bytes: i64?;
    /// Limits the maximum number of PIDs in the container. Set `0` for unlimited.
    pub pids: i64?;

    pub static fn default(): Limit {
        return Limit{
            .nano_cp_us = null,
            .memory_bytes = null,
            .pids = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// ManagerStatus represents the status of a manager.  It provides the current status of a node's manager component, if the node is a manager.
pub struct ManagerStatus {
    pub leader: bool?;
    pub reachability: Reachability?;
    /// The IP address and port at which the manager is reachable.
    pub addr: ([]const u8)?;

    pub static fn default(): ManagerStatus {
        return ManagerStatus{
            .leader = null,
            .reachability = null,
            .addr = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// Optional configuration for the `bind` type.
pub struct MountBindOptions {
    /// A propagation mode with the value `[r]private`, `[r]shared`, or `[r]slave`.
    pub propagation: MountBindOptionsPropagationEnum?;
    /// Disable recursive bind mount.
    pub non_recursive: bool?;

    pub static fn default(): MountBindOptions {
        return MountBindOptions{
            .propagation = null,
            .non_recursive = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// A mount point inside a container
pub struct MountPoint {
    pub typ: ([]const u8)?;
    pub name: ([]const u8)?;
    pub source: ([]const u8)?;
    pub destination: ([]const u8)?;
    pub driver: ([]const u8)?;
    pub mode: ([]const u8)?;
    pub rw: bool?;
    pub propagation: ([]const u8)?;

    pub static fn default(): MountPoint {
        return MountPoint{
            .typ = null,
            .name = null,
            .source = null,
            .destination = null,
            .driver = null,
            .mode = null,
            .rw = null,
            .propagation = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 8;
    }
}

/// Optional configuration for the `tmpfs` type.
pub struct MountTmpfsOptions {
    /// The size for the tmpfs mount in bytes.
    pub size_bytes: i64?;
    /// The permission mode for the tmpfs mount in an integer.
    pub mode: i64?;

    pub static fn default(): MountTmpfsOptions {
        return MountTmpfsOptions{
            .size_bytes = null,
            .mode = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Map of driver specific options
pub struct MountVolumeOptionsDriverConfig {
    /// Name of the driver to use to create the volume.
    pub name: ([]const u8)?;
    /// key/value map of driver specific options.
    pub options: ([]const KeyValue)?;

    pub static fn default(): MountVolumeOptionsDriverConfig {
        return MountVolumeOptionsDriverConfig{
            .name = null,
            .options = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Specifies how a service should be attached to a particular network.
pub struct NetworkAttachmentConfig {
    /// The target network for attachment. Must be a network name or ID.
    pub target: ([]const u8)?;
    /// Discoverable alternate names for the service on this network.
    pub aliases: ([]const []const u8)?;
    /// Driver attachment options for the network target.
    pub driver_opts: ([]const KeyValue)?;

    pub static fn default(): NetworkAttachmentConfig {
        return NetworkAttachmentConfig{
            .target = null,
            .aliases = null,
            .driver_opts = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct NetworkContainer {
    pub name: ([]const u8)?;
    pub endpoint_id: ([]const u8)?;
    pub mac_address: ([]const u8)?;
    pub ipv4_address: ([]const u8)?;
    pub ipv6_address: ([]const u8)?;

    pub static fn default(): NetworkContainer {
        return NetworkContainer{
            .name = null,
            .endpoint_id = null,
            .mac_address = null,
            .ipv4_address = null,
            .ipv6_address = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 5;
    }
}

pub struct NetworkCreateResponse {
    /// The ID of the created network.
    pub id: ([]const u8)?;
    pub warning: ([]const u8)?;

    pub static fn default(): NetworkCreateResponse {
        return NetworkCreateResponse{
            .id = null,
            .warning = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct NetworkPruneResponse {
    /// Networks that were deleted
    pub networks_deleted: ([]const []const u8)?;

    pub static fn default(): NetworkPruneResponse {
        return NetworkPruneResponse{
            .networks_deleted = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// NetworkingConfig represents the container's networking configuration for each of its interfaces. It is used for the networking configs specified in the `docker create` and `docker network connect` commands.
pub struct NetworkingConfig {
    /// A mapping of network name to endpoint configuration for that network.
    pub endpoints_config: ([]const KeyValue)?;

    pub static fn default(): NetworkingConfig {
        return NetworkingConfig{
            .endpoints_config = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct NodeSpec {
    /// Name for the node.
    pub name: ([]const u8)?;
    /// User-defined key/value metadata.
    pub labels: ([]const KeyValue)?;
    /// Role of the node.
    pub role: NodeSpecRoleEnum?;
    /// Availability of the node.
    pub availability: NodeSpecAvailabilityEnum?;

    pub static fn default(): NodeSpec {
        return NodeSpec{
            .name = null,
            .labels = null,
            .role = null,
            .availability = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// NodeStatus represents the status of a node.  It provides the current status of the node, as seen by the manager.
pub struct NodeStatus {
    pub state: NodeState?;
    pub message: ([]const u8)?;
    /// IP address of the node.
    pub addr: ([]const u8)?;

    pub static fn default(): NodeStatus {
        return NodeStatus{
            .state = null,
            .message = null,
            .addr = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// The version number of the object such as node, service, etc. This is needed to avoid conflicting writes. The client must send the version number along with the modified specification when updating these objects.  This approach ensures safe concurrency and determinism in that the change on the object may not be applied if the version number has changed from the last read. In other words, if two update requests specify the same base version, only one of the requests can succeed. As a result, two separate update requests that happen at the same time will not unintentionally overwrite each other.
pub struct ObjectVersion {
    pub index: u64?;

    pub static fn default(): ObjectVersion {
        return ObjectVersion{
            .index = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

/// Represents a peer-node in the swarm
pub struct PeerNode {
    /// Unique identifier of for this node in the swarm.
    pub node_id: ([]const u8)?;
    /// IP address and ports at which this node can be reached.
    pub addr: ([]const u8)?;

    pub static fn default(): PeerNode {
        return PeerNode{
            .node_id = null,
            .addr = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

/// Platform represents the platform (Arch/OS).
pub struct Platform {
    /// Architecture represents the hardware architecture (for example, `x86_64`).
    pub architecture: ([]const u8)?;
    /// OS represents the Operating System (for example, `linux` or `windows`).
    pub os: ([]const u8)?;

    pub static fn default(): Platform {
        return Platform{
            .architecture = null,
            .os = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct PluginConfigArgs {
    pub name: []const u8;
    pub description: []const u8;
    pub settable: []const []const u8;
    pub value: []const []const u8;

    pub static fn default(): PluginConfigArgs {
        return PluginConfigArgs{
            .name = "",
            .description = "",
            .settable = &.{},
            .value = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct PluginConfigNetwork {
    pub typ: []const u8;

    pub static fn default(): PluginConfigNetwork {
        return PluginConfigNetwork{
            .typ = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 1;
    }
}

pub struct PluginConfigRootfs {
    pub typ: ([]const u8)?;
    pub diff_ids: ([]const []const u8)?;

    pub static fn default(): PluginConfigRootfs {
        return PluginConfigRootfs{
            .typ = null,
            .diff_ids = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct PluginConfigUser {
    pub uid: u32?;
    pub gid: u32?;

    pub static fn default(): PluginConfigUser {
        return PluginConfigUser{
            .uid = null,
            .gid = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

pub struct PluginDevice {
    pub name: []const u8;
    pub description: []const u8;
    pub settable: []const []const u8;
    pub path: []const u8;

    pub static fn default(): PluginDevice {
        return PluginDevice{
            .name = "",
            .description = "",
            .settable = &.{},
            .path = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct PluginEnv {
    pub name: []const u8;
    pub description: []const u8;
    pub settable: []const []const u8;
    pub value: []const u8;

    pub static fn default(): PluginEnv {
        return PluginEnv{
            .name = "",
            .description = "",
            .settable = &.{},
            .value = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

pub struct PluginInterfaceType {
    pub prefix: []const u8;
    pub capability: []const u8;
    pub version: []const u8;

    pub static fn default(): PluginInterfaceType {
        return PluginInterfaceType{
            .prefix = "",
            .capability = "",
            .version = "",
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

pub struct PluginMount {
    pub name: []const u8;
    pub description: []const u8;
    pub settable: []const []const u8;
    pub source: []const u8;
    pub destination: []const u8;
    pub typ: []const u8;
    pub options: []const []const u8;

    pub static fn default(): PluginMount {
        return PluginMount{
            .name = "",
            .description = "",
            .settable = &.{},
            .source = "",
            .destination = "",
            .typ = "",
            .options = &.{},
        };
    }

    pub static fn fieldCount(): usize {
        return 7;
    }
}

/// Describes a permission the user has to accept upon installing the plugin.
pub struct PluginPrivilegeItem {
    pub name: ([]const u8)?;
    pub description: ([]const u8)?;
    pub value: ([]const []const u8)?;

    pub static fn default(): PluginPrivilegeItem {
        return PluginPrivilegeItem{
            .name = null,
            .description = null,
            .value = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 3;
    }
}

/// Available plugins per type.  <p><br /></p>  > **Note**: Only unmanaged (V1) plugins are included in this list. > V1 plugins are \"lazily\" loaded, and are not returned in this list > if there is no resource using the plugin.
pub struct PluginsInfo {
    /// Names of available volume-drivers, and network-driver plugins.
    pub volume: ([]const []const u8)?;
    /// Names of available network-drivers, and network-driver plugins.
    pub network: ([]const []const u8)?;
    /// Names of available authorization plugins.
    pub authorization: ([]const []const u8)?;
    /// Names of available logging-drivers, and logging-driver plugins.
    pub log: ([]const []const u8)?;

    pub static fn default(): PluginsInfo {
        return PluginsInfo{
            .volume = null,
            .network = null,
            .authorization = null,
            .log = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// An open port on a container
pub struct Port {
    /// Host IP address that the container's port is mapped to
    pub ip: ([]const u8)?;
    /// Port on the container
    pub private_port: i64;
    /// Port exposed on the host
    pub public_port: i64?;
    pub typ: PortTypeEnum?;

    pub static fn default(): Port {
        return Port{
            .ip = null,
            .private_port = 0,
            .public_port = null,
            .typ = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 4;
    }
}

/// PortBinding represents a binding between a host IP address and a host port.
pub struct PortBinding {
    /// Host IP address that the container's port is mapped to.
    pub host_ip: ([]const u8)?;
    /// Host port number that the container's port is mapped to.
    pub host_port: ([]const u8)?;

    pub static fn default(): PortBinding {
        return PortBinding{
            .host_ip = null,
            .host_port = null,
        };
    }

    pub static fn fieldCount(): usize {
        return 2;
    }
}

