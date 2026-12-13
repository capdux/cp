// Docker Engine API v1.41 model enums (30 enums)
// 1:1 port from crates.io/bollard-stubs@1.41.0/src/models.rs

const std = @import("std");

pub enum ContainerStateStatusEnum {
    EMPTY,
    CREATED,
    RUNNING,
    PAUSED,
    RESTARTING,
    REMOVING,
    EXITED,
    DEAD,

    pub static fn default(): ContainerStateStatusEnum {
        return ContainerStateStatusEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ContainerStateStatusEnum.EMPTY => return "",
            ContainerStateStatusEnum.CREATED => return "created",
            ContainerStateStatusEnum.RUNNING => return "running",
            ContainerStateStatusEnum.PAUSED => return "paused",
            ContainerStateStatusEnum.RESTARTING => return "restarting",
            ContainerStateStatusEnum.REMOVING => return "removing",
            ContainerStateStatusEnum.EXITED => return "exited",
            ContainerStateStatusEnum.DEAD => return "dead",
        }
    }

    pub static fn fromStr(s: []const u8): ContainerStateStatusEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ContainerStateStatusEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "created")) {
            return ContainerStateStatusEnum.CREATED;
        }
        if (std.mem.eql(u8, s, "running")) {
            return ContainerStateStatusEnum.RUNNING;
        }
        if (std.mem.eql(u8, s, "paused")) {
            return ContainerStateStatusEnum.PAUSED;
        }
        if (std.mem.eql(u8, s, "restarting")) {
            return ContainerStateStatusEnum.RESTARTING;
        }
        if (std.mem.eql(u8, s, "removing")) {
            return ContainerStateStatusEnum.REMOVING;
        }
        if (std.mem.eql(u8, s, "exited")) {
            return ContainerStateStatusEnum.EXITED;
        }
        if (std.mem.eql(u8, s, "dead")) {
            return ContainerStateStatusEnum.DEAD;
        }
        return null;
    }
}

pub enum EndpointPortConfigProtocolEnum {
    EMPTY,
    TCP,
    UDP,
    SCTP,

    pub static fn default(): EndpointPortConfigProtocolEnum {
        return EndpointPortConfigProtocolEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            EndpointPortConfigProtocolEnum.EMPTY => return "",
            EndpointPortConfigProtocolEnum.TCP => return "tcp",
            EndpointPortConfigProtocolEnum.UDP => return "udp",
            EndpointPortConfigProtocolEnum.SCTP => return "sctp",
        }
    }

    pub static fn fromStr(s: []const u8): EndpointPortConfigProtocolEnum? {
        if (std.mem.eql(u8, s, "")) {
            return EndpointPortConfigProtocolEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "tcp")) {
            return EndpointPortConfigProtocolEnum.TCP;
        }
        if (std.mem.eql(u8, s, "udp")) {
            return EndpointPortConfigProtocolEnum.UDP;
        }
        if (std.mem.eql(u8, s, "sctp")) {
            return EndpointPortConfigProtocolEnum.SCTP;
        }
        return null;
    }
}

pub enum EndpointPortConfigPublishModeEnum {
    EMPTY,
    INGRESS,
    HOST,

    pub static fn default(): EndpointPortConfigPublishModeEnum {
        return EndpointPortConfigPublishModeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            EndpointPortConfigPublishModeEnum.EMPTY => return "",
            EndpointPortConfigPublishModeEnum.INGRESS => return "ingress",
            EndpointPortConfigPublishModeEnum.HOST => return "host",
        }
    }

    pub static fn fromStr(s: []const u8): EndpointPortConfigPublishModeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return EndpointPortConfigPublishModeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "ingress")) {
            return EndpointPortConfigPublishModeEnum.INGRESS;
        }
        if (std.mem.eql(u8, s, "host")) {
            return EndpointPortConfigPublishModeEnum.HOST;
        }
        return null;
    }
}

pub enum EndpointSpecModeEnum {
    EMPTY,
    VIP,
    DNSRR,

    pub static fn default(): EndpointSpecModeEnum {
        return EndpointSpecModeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            EndpointSpecModeEnum.EMPTY => return "",
            EndpointSpecModeEnum.VIP => return "vip",
            EndpointSpecModeEnum.DNSRR => return "dnsrr",
        }
    }

    pub static fn fromStr(s: []const u8): EndpointSpecModeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return EndpointSpecModeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "vip")) {
            return EndpointSpecModeEnum.VIP;
        }
        if (std.mem.eql(u8, s, "dnsrr")) {
            return EndpointSpecModeEnum.DNSRR;
        }
        return null;
    }
}

pub enum HealthStatusEnum {
    EMPTY,
    NONE,
    STARTING,
    HEALTHY,
    UNHEALTHY,

    pub static fn default(): HealthStatusEnum {
        return HealthStatusEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            HealthStatusEnum.EMPTY => return "",
            HealthStatusEnum.NONE => return "none",
            HealthStatusEnum.STARTING => return "starting",
            HealthStatusEnum.HEALTHY => return "healthy",
            HealthStatusEnum.UNHEALTHY => return "unhealthy",
        }
    }

    pub static fn fromStr(s: []const u8): HealthStatusEnum? {
        if (std.mem.eql(u8, s, "")) {
            return HealthStatusEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "none")) {
            return HealthStatusEnum.NONE;
        }
        if (std.mem.eql(u8, s, "starting")) {
            return HealthStatusEnum.STARTING;
        }
        if (std.mem.eql(u8, s, "healthy")) {
            return HealthStatusEnum.HEALTHY;
        }
        if (std.mem.eql(u8, s, "unhealthy")) {
            return HealthStatusEnum.UNHEALTHY;
        }
        return null;
    }
}

/// Current local status of this node.
/// Enumeration of values.
/// Since this enum's variants do not hold data, we can easily define them them as `#[repr(C)]`
/// which helps with FFI.
pub enum LocalNodeState {
    EMPTY,
    INACTIVE,
    PENDING,
    ACTIVE,
    ERROR,
    LOCKED,

    pub static fn default(): LocalNodeState {
        return LocalNodeState.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            LocalNodeState.EMPTY => return "",
            LocalNodeState.INACTIVE => return "inactive",
            LocalNodeState.PENDING => return "pending",
            LocalNodeState.ACTIVE => return "active",
            LocalNodeState.ERROR => return "error",
            LocalNodeState.LOCKED => return "locked",
        }
    }

    pub static fn fromStr(s: []const u8): LocalNodeState? {
        if (std.mem.eql(u8, s, "")) {
            return LocalNodeState.EMPTY;
        }
        if (std.mem.eql(u8, s, "inactive")) {
            return LocalNodeState.INACTIVE;
        }
        if (std.mem.eql(u8, s, "pending")) {
            return LocalNodeState.PENDING;
        }
        if (std.mem.eql(u8, s, "active")) {
            return LocalNodeState.ACTIVE;
        }
        if (std.mem.eql(u8, s, "error")) {
            return LocalNodeState.ERROR;
        }
        if (std.mem.eql(u8, s, "locked")) {
            return LocalNodeState.LOCKED;
        }
        return null;
    }
}

pub enum MountTypeEnum {
    EMPTY,
    BIND,
    VOLUME,
    TMPFS,
    NPIPE,

    pub static fn default(): MountTypeEnum {
        return MountTypeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            MountTypeEnum.EMPTY => return "",
            MountTypeEnum.BIND => return "bind",
            MountTypeEnum.VOLUME => return "volume",
            MountTypeEnum.TMPFS => return "tmpfs",
            MountTypeEnum.NPIPE => return "npipe",
        }
    }

    pub static fn fromStr(s: []const u8): MountTypeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return MountTypeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "bind")) {
            return MountTypeEnum.BIND;
        }
        if (std.mem.eql(u8, s, "volume")) {
            return MountTypeEnum.VOLUME;
        }
        if (std.mem.eql(u8, s, "tmpfs")) {
            return MountTypeEnum.TMPFS;
        }
        if (std.mem.eql(u8, s, "npipe")) {
            return MountTypeEnum.NPIPE;
        }
        return null;
    }
}

pub enum MountBindOptionsPropagationEnum {
    EMPTY,
    PRIVATE,
    RPRIVATE,
    SHARED,
    RSHARED,
    SLAVE,
    RSLAVE,

    pub static fn default(): MountBindOptionsPropagationEnum {
        return MountBindOptionsPropagationEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            MountBindOptionsPropagationEnum.EMPTY => return "",
            MountBindOptionsPropagationEnum.PRIVATE => return "private",
            MountBindOptionsPropagationEnum.RPRIVATE => return "rprivate",
            MountBindOptionsPropagationEnum.SHARED => return "shared",
            MountBindOptionsPropagationEnum.RSHARED => return "rshared",
            MountBindOptionsPropagationEnum.SLAVE => return "slave",
            MountBindOptionsPropagationEnum.RSLAVE => return "rslave",
        }
    }

    pub static fn fromStr(s: []const u8): MountBindOptionsPropagationEnum? {
        if (std.mem.eql(u8, s, "")) {
            return MountBindOptionsPropagationEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "private")) {
            return MountBindOptionsPropagationEnum.PRIVATE;
        }
        if (std.mem.eql(u8, s, "rprivate")) {
            return MountBindOptionsPropagationEnum.RPRIVATE;
        }
        if (std.mem.eql(u8, s, "shared")) {
            return MountBindOptionsPropagationEnum.SHARED;
        }
        if (std.mem.eql(u8, s, "rshared")) {
            return MountBindOptionsPropagationEnum.RSHARED;
        }
        if (std.mem.eql(u8, s, "slave")) {
            return MountBindOptionsPropagationEnum.SLAVE;
        }
        if (std.mem.eql(u8, s, "rslave")) {
            return MountBindOptionsPropagationEnum.RSLAVE;
        }
        return null;
    }
}

pub enum NodeSpecRoleEnum {
    EMPTY,
    WORKER,
    MANAGER,

    pub static fn default(): NodeSpecRoleEnum {
        return NodeSpecRoleEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            NodeSpecRoleEnum.EMPTY => return "",
            NodeSpecRoleEnum.WORKER => return "worker",
            NodeSpecRoleEnum.MANAGER => return "manager",
        }
    }

    pub static fn fromStr(s: []const u8): NodeSpecRoleEnum? {
        if (std.mem.eql(u8, s, "")) {
            return NodeSpecRoleEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "worker")) {
            return NodeSpecRoleEnum.WORKER;
        }
        if (std.mem.eql(u8, s, "manager")) {
            return NodeSpecRoleEnum.MANAGER;
        }
        return null;
    }
}

pub enum NodeSpecAvailabilityEnum {
    EMPTY,
    ACTIVE,
    PAUSE,
    DRAIN,

    pub static fn default(): NodeSpecAvailabilityEnum {
        return NodeSpecAvailabilityEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            NodeSpecAvailabilityEnum.EMPTY => return "",
            NodeSpecAvailabilityEnum.ACTIVE => return "active",
            NodeSpecAvailabilityEnum.PAUSE => return "pause",
            NodeSpecAvailabilityEnum.DRAIN => return "drain",
        }
    }

    pub static fn fromStr(s: []const u8): NodeSpecAvailabilityEnum? {
        if (std.mem.eql(u8, s, "")) {
            return NodeSpecAvailabilityEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "active")) {
            return NodeSpecAvailabilityEnum.ACTIVE;
        }
        if (std.mem.eql(u8, s, "pause")) {
            return NodeSpecAvailabilityEnum.PAUSE;
        }
        if (std.mem.eql(u8, s, "drain")) {
            return NodeSpecAvailabilityEnum.DRAIN;
        }
        return null;
    }
}

/// NodeState represents the state of a node.
/// Enumeration of values.
/// Since this enum's variants do not hold data, we can easily define them them as `#[repr(C)]`
/// which helps with FFI.
pub enum NodeState {
    UNKNOWN,
    DOWN,
    READY,
    DISCONNECTED,

    pub static fn default(): NodeState {
        return NodeState.UNKNOWN;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            NodeState.UNKNOWN => return "unknown",
            NodeState.DOWN => return "down",
            NodeState.READY => return "ready",
            NodeState.DISCONNECTED => return "disconnected",
        }
    }

    pub static fn fromStr(s: []const u8): NodeState? {
        if (std.mem.eql(u8, s, "unknown")) {
            return NodeState.UNKNOWN;
        }
        if (std.mem.eql(u8, s, "down")) {
            return NodeState.DOWN;
        }
        if (std.mem.eql(u8, s, "ready")) {
            return NodeState.READY;
        }
        if (std.mem.eql(u8, s, "disconnected")) {
            return NodeState.DISCONNECTED;
        }
        return null;
    }
}

pub enum PluginConfigInterfaceProtocolSchemeEnum {
    EMPTY,
    MOBY_PLUGINS_HTTP_V1,

    pub static fn default(): PluginConfigInterfaceProtocolSchemeEnum {
        return PluginConfigInterfaceProtocolSchemeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            PluginConfigInterfaceProtocolSchemeEnum.EMPTY => return "",
            PluginConfigInterfaceProtocolSchemeEnum.MOBY_PLUGINS_HTTP_V1 => return "moby.plugins.http/v1",
        }
    }

    pub static fn fromStr(s: []const u8): PluginConfigInterfaceProtocolSchemeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return PluginConfigInterfaceProtocolSchemeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "moby.plugins.http/v1")) {
            return PluginConfigInterfaceProtocolSchemeEnum.MOBY_PLUGINS_HTTP_V1;
        }
        return null;
    }
}

pub enum PortTypeEnum {
    EMPTY,
    TCP,
    UDP,
    SCTP,

    pub static fn default(): PortTypeEnum {
        return PortTypeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            PortTypeEnum.EMPTY => return "",
            PortTypeEnum.TCP => return "tcp",
            PortTypeEnum.UDP => return "udp",
            PortTypeEnum.SCTP => return "sctp",
        }
    }

    pub static fn fromStr(s: []const u8): PortTypeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return PortTypeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "tcp")) {
            return PortTypeEnum.TCP;
        }
        if (std.mem.eql(u8, s, "udp")) {
            return PortTypeEnum.UDP;
        }
        if (std.mem.eql(u8, s, "sctp")) {
            return PortTypeEnum.SCTP;
        }
        return null;
    }
}

/// Reachability represents the reachability of a node.
/// Enumeration of values.
/// Since this enum's variants do not hold data, we can easily define them them as `#[repr(C)]`
/// which helps with FFI.
pub enum Reachability {
    UNKNOWN,
    UNREACHABLE,
    REACHABLE,

    pub static fn default(): Reachability {
        return Reachability.UNKNOWN;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            Reachability.UNKNOWN => return "unknown",
            Reachability.UNREACHABLE => return "unreachable",
            Reachability.REACHABLE => return "reachable",
        }
    }

    pub static fn fromStr(s: []const u8): Reachability? {
        if (std.mem.eql(u8, s, "unknown")) {
            return Reachability.UNKNOWN;
        }
        if (std.mem.eql(u8, s, "unreachable")) {
            return Reachability.UNREACHABLE;
        }
        if (std.mem.eql(u8, s, "reachable")) {
            return Reachability.REACHABLE;
        }
        return null;
    }
}

pub enum RestartPolicyNameEnum {
    EMPTY,
    ALWAYS,
    UNLESS_STOPPED,
    ON_FAILURE,
    NO,

    pub static fn default(): RestartPolicyNameEnum {
        return RestartPolicyNameEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            RestartPolicyNameEnum.EMPTY => return "",
            RestartPolicyNameEnum.ALWAYS => return "always",
            RestartPolicyNameEnum.UNLESS_STOPPED => return "unless-stopped",
            RestartPolicyNameEnum.ON_FAILURE => return "on-failure",
            RestartPolicyNameEnum.NO => return "no",
        }
    }

    pub static fn fromStr(s: []const u8): RestartPolicyNameEnum? {
        if (std.mem.eql(u8, s, "")) {
            return RestartPolicyNameEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "always")) {
            return RestartPolicyNameEnum.ALWAYS;
        }
        if (std.mem.eql(u8, s, "unless-stopped")) {
            return RestartPolicyNameEnum.UNLESS_STOPPED;
        }
        if (std.mem.eql(u8, s, "on-failure")) {
            return RestartPolicyNameEnum.ON_FAILURE;
        }
        if (std.mem.eql(u8, s, "no")) {
            return RestartPolicyNameEnum.NO;
        }
        return null;
    }
}

pub enum ServiceSpecRollbackConfigFailureActionEnum {
    EMPTY,
    CONTINUE,
    PAUSE,

    pub static fn default(): ServiceSpecRollbackConfigFailureActionEnum {
        return ServiceSpecRollbackConfigFailureActionEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ServiceSpecRollbackConfigFailureActionEnum.EMPTY => return "",
            ServiceSpecRollbackConfigFailureActionEnum.CONTINUE => return "continue",
            ServiceSpecRollbackConfigFailureActionEnum.PAUSE => return "pause",
        }
    }

    pub static fn fromStr(s: []const u8): ServiceSpecRollbackConfigFailureActionEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ServiceSpecRollbackConfigFailureActionEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "continue")) {
            return ServiceSpecRollbackConfigFailureActionEnum.CONTINUE;
        }
        if (std.mem.eql(u8, s, "pause")) {
            return ServiceSpecRollbackConfigFailureActionEnum.PAUSE;
        }
        return null;
    }
}

pub enum ServiceSpecRollbackConfigOrderEnum {
    EMPTY,
    STOP_FIRST,
    START_FIRST,

    pub static fn default(): ServiceSpecRollbackConfigOrderEnum {
        return ServiceSpecRollbackConfigOrderEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ServiceSpecRollbackConfigOrderEnum.EMPTY => return "",
            ServiceSpecRollbackConfigOrderEnum.STOP_FIRST => return "stop-first",
            ServiceSpecRollbackConfigOrderEnum.START_FIRST => return "start-first",
        }
    }

    pub static fn fromStr(s: []const u8): ServiceSpecRollbackConfigOrderEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ServiceSpecRollbackConfigOrderEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "stop-first")) {
            return ServiceSpecRollbackConfigOrderEnum.STOP_FIRST;
        }
        if (std.mem.eql(u8, s, "start-first")) {
            return ServiceSpecRollbackConfigOrderEnum.START_FIRST;
        }
        return null;
    }
}

pub enum ServiceSpecUpdateConfigFailureActionEnum {
    EMPTY,
    CONTINUE,
    PAUSE,
    ROLLBACK,

    pub static fn default(): ServiceSpecUpdateConfigFailureActionEnum {
        return ServiceSpecUpdateConfigFailureActionEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ServiceSpecUpdateConfigFailureActionEnum.EMPTY => return "",
            ServiceSpecUpdateConfigFailureActionEnum.CONTINUE => return "continue",
            ServiceSpecUpdateConfigFailureActionEnum.PAUSE => return "pause",
            ServiceSpecUpdateConfigFailureActionEnum.ROLLBACK => return "rollback",
        }
    }

    pub static fn fromStr(s: []const u8): ServiceSpecUpdateConfigFailureActionEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ServiceSpecUpdateConfigFailureActionEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "continue")) {
            return ServiceSpecUpdateConfigFailureActionEnum.CONTINUE;
        }
        if (std.mem.eql(u8, s, "pause")) {
            return ServiceSpecUpdateConfigFailureActionEnum.PAUSE;
        }
        if (std.mem.eql(u8, s, "rollback")) {
            return ServiceSpecUpdateConfigFailureActionEnum.ROLLBACK;
        }
        return null;
    }
}

pub enum ServiceSpecUpdateConfigOrderEnum {
    EMPTY,
    STOP_FIRST,
    START_FIRST,

    pub static fn default(): ServiceSpecUpdateConfigOrderEnum {
        return ServiceSpecUpdateConfigOrderEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ServiceSpecUpdateConfigOrderEnum.EMPTY => return "",
            ServiceSpecUpdateConfigOrderEnum.STOP_FIRST => return "stop-first",
            ServiceSpecUpdateConfigOrderEnum.START_FIRST => return "start-first",
        }
    }

    pub static fn fromStr(s: []const u8): ServiceSpecUpdateConfigOrderEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ServiceSpecUpdateConfigOrderEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "stop-first")) {
            return ServiceSpecUpdateConfigOrderEnum.STOP_FIRST;
        }
        if (std.mem.eql(u8, s, "start-first")) {
            return ServiceSpecUpdateConfigOrderEnum.START_FIRST;
        }
        return null;
    }
}

pub enum ServiceUpdateStatusStateEnum {
    EMPTY,
    UPDATING,
    PAUSED,
    COMPLETED,
    ROLLBACK_STARTED,
    ROLLBACK_PAUSED,
    ROLLBACK_COMPLETED,

    pub static fn default(): ServiceUpdateStatusStateEnum {
        return ServiceUpdateStatusStateEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            ServiceUpdateStatusStateEnum.EMPTY => return "",
            ServiceUpdateStatusStateEnum.UPDATING => return "updating",
            ServiceUpdateStatusStateEnum.PAUSED => return "paused",
            ServiceUpdateStatusStateEnum.COMPLETED => return "completed",
            ServiceUpdateStatusStateEnum.ROLLBACK_STARTED => return "rollback_started",
            ServiceUpdateStatusStateEnum.ROLLBACK_PAUSED => return "rollback_paused",
            ServiceUpdateStatusStateEnum.ROLLBACK_COMPLETED => return "rollback_completed",
        }
    }

    pub static fn fromStr(s: []const u8): ServiceUpdateStatusStateEnum? {
        if (std.mem.eql(u8, s, "")) {
            return ServiceUpdateStatusStateEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "updating")) {
            return ServiceUpdateStatusStateEnum.UPDATING;
        }
        if (std.mem.eql(u8, s, "paused")) {
            return ServiceUpdateStatusStateEnum.PAUSED;
        }
        if (std.mem.eql(u8, s, "completed")) {
            return ServiceUpdateStatusStateEnum.COMPLETED;
        }
        if (std.mem.eql(u8, s, "rollback_started")) {
            return ServiceUpdateStatusStateEnum.ROLLBACK_STARTED;
        }
        if (std.mem.eql(u8, s, "rollback_paused")) {
            return ServiceUpdateStatusStateEnum.ROLLBACK_PAUSED;
        }
        if (std.mem.eql(u8, s, "rollback_completed")) {
            return ServiceUpdateStatusStateEnum.ROLLBACK_COMPLETED;
        }
        return null;
    }
}

pub enum SwarmSpecCaConfigExternalCAsProtocolEnum {
    EMPTY,
    CFSSL,

    pub static fn default(): SwarmSpecCaConfigExternalCAsProtocolEnum {
        return SwarmSpecCaConfigExternalCAsProtocolEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            SwarmSpecCaConfigExternalCAsProtocolEnum.EMPTY => return "",
            SwarmSpecCaConfigExternalCAsProtocolEnum.CFSSL => return "cfssl",
        }
    }

    pub static fn fromStr(s: []const u8): SwarmSpecCaConfigExternalCAsProtocolEnum? {
        if (std.mem.eql(u8, s, "")) {
            return SwarmSpecCaConfigExternalCAsProtocolEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "cfssl")) {
            return SwarmSpecCaConfigExternalCAsProtocolEnum.CFSSL;
        }
        return null;
    }
}

pub enum SystemInfoCgroupDriverEnum {
    EMPTY,
    CGROUPFS,
    SYSTEMD,
    NONE,

    pub static fn default(): SystemInfoCgroupDriverEnum {
        return SystemInfoCgroupDriverEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            SystemInfoCgroupDriverEnum.EMPTY => return "",
            SystemInfoCgroupDriverEnum.CGROUPFS => return "cgroupfs",
            SystemInfoCgroupDriverEnum.SYSTEMD => return "systemd",
            SystemInfoCgroupDriverEnum.NONE => return "none",
        }
    }

    pub static fn fromStr(s: []const u8): SystemInfoCgroupDriverEnum? {
        if (std.mem.eql(u8, s, "")) {
            return SystemInfoCgroupDriverEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "cgroupfs")) {
            return SystemInfoCgroupDriverEnum.CGROUPFS;
        }
        if (std.mem.eql(u8, s, "systemd")) {
            return SystemInfoCgroupDriverEnum.SYSTEMD;
        }
        if (std.mem.eql(u8, s, "none")) {
            return SystemInfoCgroupDriverEnum.NONE;
        }
        return null;
    }
}

pub enum SystemInfoCgroupVersionEnum {
    EMPTY,
    _1,
    _2,

    pub static fn default(): SystemInfoCgroupVersionEnum {
        return SystemInfoCgroupVersionEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            SystemInfoCgroupVersionEnum.EMPTY => return "",
            SystemInfoCgroupVersionEnum._1 => return "1",
            SystemInfoCgroupVersionEnum._2 => return "2",
        }
    }

    pub static fn fromStr(s: []const u8): SystemInfoCgroupVersionEnum? {
        if (std.mem.eql(u8, s, "")) {
            return SystemInfoCgroupVersionEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "1")) {
            return SystemInfoCgroupVersionEnum._1;
        }
        if (std.mem.eql(u8, s, "2")) {
            return SystemInfoCgroupVersionEnum._2;
        }
        return null;
    }
}

pub enum SystemInfoIsolationEnum {
    EMPTY,
    DEFAULT,
    HYPERV,
    PROCESS,

    pub static fn default(): SystemInfoIsolationEnum {
        return SystemInfoIsolationEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            SystemInfoIsolationEnum.EMPTY => return "",
            SystemInfoIsolationEnum.DEFAULT => return "default",
            SystemInfoIsolationEnum.HYPERV => return "hyperv",
            SystemInfoIsolationEnum.PROCESS => return "process",
        }
    }

    pub static fn fromStr(s: []const u8): SystemInfoIsolationEnum? {
        if (std.mem.eql(u8, s, "")) {
            return SystemInfoIsolationEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "default")) {
            return SystemInfoIsolationEnum.DEFAULT;
        }
        if (std.mem.eql(u8, s, "hyperv")) {
            return SystemInfoIsolationEnum.HYPERV;
        }
        if (std.mem.eql(u8, s, "process")) {
            return SystemInfoIsolationEnum.PROCESS;
        }
        return null;
    }
}

pub enum TaskSpecContainerSpecIsolationEnum {
    EMPTY,
    DEFAULT,
    PROCESS,
    HYPERV,

    pub static fn default(): TaskSpecContainerSpecIsolationEnum {
        return TaskSpecContainerSpecIsolationEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            TaskSpecContainerSpecIsolationEnum.EMPTY => return "",
            TaskSpecContainerSpecIsolationEnum.DEFAULT => return "default",
            TaskSpecContainerSpecIsolationEnum.PROCESS => return "process",
            TaskSpecContainerSpecIsolationEnum.HYPERV => return "hyperv",
        }
    }

    pub static fn fromStr(s: []const u8): TaskSpecContainerSpecIsolationEnum? {
        if (std.mem.eql(u8, s, "")) {
            return TaskSpecContainerSpecIsolationEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "default")) {
            return TaskSpecContainerSpecIsolationEnum.DEFAULT;
        }
        if (std.mem.eql(u8, s, "process")) {
            return TaskSpecContainerSpecIsolationEnum.PROCESS;
        }
        if (std.mem.eql(u8, s, "hyperv")) {
            return TaskSpecContainerSpecIsolationEnum.HYPERV;
        }
        return null;
    }
}

pub enum TaskSpecRestartPolicyConditionEnum {
    EMPTY,
    NONE,
    ON_FAILURE,
    ANY,

    pub static fn default(): TaskSpecRestartPolicyConditionEnum {
        return TaskSpecRestartPolicyConditionEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            TaskSpecRestartPolicyConditionEnum.EMPTY => return "",
            TaskSpecRestartPolicyConditionEnum.NONE => return "none",
            TaskSpecRestartPolicyConditionEnum.ON_FAILURE => return "on-failure",
            TaskSpecRestartPolicyConditionEnum.ANY => return "any",
        }
    }

    pub static fn fromStr(s: []const u8): TaskSpecRestartPolicyConditionEnum? {
        if (std.mem.eql(u8, s, "")) {
            return TaskSpecRestartPolicyConditionEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "none")) {
            return TaskSpecRestartPolicyConditionEnum.NONE;
        }
        if (std.mem.eql(u8, s, "on-failure")) {
            return TaskSpecRestartPolicyConditionEnum.ON_FAILURE;
        }
        if (std.mem.eql(u8, s, "any")) {
            return TaskSpecRestartPolicyConditionEnum.ANY;
        }
        return null;
    }
}

/// Enumeration of values.
/// Since this enum's variants do not hold data, we can easily define them them as `#[repr(C)]`
/// which helps with FFI.
pub enum TaskState {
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
    ORPHANED,

    pub static fn default(): TaskState {
        return TaskState.NEW;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            TaskState.NEW => return "new",
            TaskState.ALLOCATED => return "allocated",
            TaskState.PENDING => return "pending",
            TaskState.ASSIGNED => return "assigned",
            TaskState.ACCEPTED => return "accepted",
            TaskState.PREPARING => return "preparing",
            TaskState.READY => return "ready",
            TaskState.STARTING => return "starting",
            TaskState.RUNNING => return "running",
            TaskState.COMPLETE => return "complete",
            TaskState.SHUTDOWN => return "shutdown",
            TaskState.FAILED => return "failed",
            TaskState.REJECTED => return "rejected",
            TaskState.REMOVE => return "remove",
            TaskState.ORPHANED => return "orphaned",
        }
    }

    pub static fn fromStr(s: []const u8): TaskState? {
        if (std.mem.eql(u8, s, "new")) {
            return TaskState.NEW;
        }
        if (std.mem.eql(u8, s, "allocated")) {
            return TaskState.ALLOCATED;
        }
        if (std.mem.eql(u8, s, "pending")) {
            return TaskState.PENDING;
        }
        if (std.mem.eql(u8, s, "assigned")) {
            return TaskState.ASSIGNED;
        }
        if (std.mem.eql(u8, s, "accepted")) {
            return TaskState.ACCEPTED;
        }
        if (std.mem.eql(u8, s, "preparing")) {
            return TaskState.PREPARING;
        }
        if (std.mem.eql(u8, s, "ready")) {
            return TaskState.READY;
        }
        if (std.mem.eql(u8, s, "starting")) {
            return TaskState.STARTING;
        }
        if (std.mem.eql(u8, s, "running")) {
            return TaskState.RUNNING;
        }
        if (std.mem.eql(u8, s, "complete")) {
            return TaskState.COMPLETE;
        }
        if (std.mem.eql(u8, s, "shutdown")) {
            return TaskState.SHUTDOWN;
        }
        if (std.mem.eql(u8, s, "failed")) {
            return TaskState.FAILED;
        }
        if (std.mem.eql(u8, s, "rejected")) {
            return TaskState.REJECTED;
        }
        if (std.mem.eql(u8, s, "remove")) {
            return TaskState.REMOVE;
        }
        if (std.mem.eql(u8, s, "orphaned")) {
            return TaskState.ORPHANED;
        }
        return null;
    }
}

pub enum VolumeScopeEnum {
    EMPTY,
    LOCAL,
    GLOBAL,

    pub static fn default(): VolumeScopeEnum {
        return VolumeScopeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            VolumeScopeEnum.EMPTY => return "",
            VolumeScopeEnum.LOCAL => return "local",
            VolumeScopeEnum.GLOBAL => return "global",
        }
    }

    pub static fn fromStr(s: []const u8): VolumeScopeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return VolumeScopeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "local")) {
            return VolumeScopeEnum.LOCAL;
        }
        if (std.mem.eql(u8, s, "global")) {
            return VolumeScopeEnum.GLOBAL;
        }
        return null;
    }
}

pub enum HostConfigCgroupnsModeEnum {
    EMPTY,
    PRIVATE,
    HOST,

    pub static fn default(): HostConfigCgroupnsModeEnum {
        return HostConfigCgroupnsModeEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            HostConfigCgroupnsModeEnum.EMPTY => return "",
            HostConfigCgroupnsModeEnum.PRIVATE => return "private",
            HostConfigCgroupnsModeEnum.HOST => return "host",
        }
    }

    pub static fn fromStr(s: []const u8): HostConfigCgroupnsModeEnum? {
        if (std.mem.eql(u8, s, "")) {
            return HostConfigCgroupnsModeEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "private")) {
            return HostConfigCgroupnsModeEnum.PRIVATE;
        }
        if (std.mem.eql(u8, s, "host")) {
            return HostConfigCgroupnsModeEnum.HOST;
        }
        return null;
    }
}

pub enum HostConfigIsolationEnum {
    EMPTY,
    DEFAULT,
    PROCESS,
    HYPERV,

    pub static fn default(): HostConfigIsolationEnum {
        return HostConfigIsolationEnum.EMPTY;
    }

    pub fn asStr(): []const u8 {
        switch (_) {
            HostConfigIsolationEnum.EMPTY => return "",
            HostConfigIsolationEnum.DEFAULT => return "default",
            HostConfigIsolationEnum.PROCESS => return "process",
            HostConfigIsolationEnum.HYPERV => return "hyperv",
        }
    }

    pub static fn fromStr(s: []const u8): HostConfigIsolationEnum? {
        if (std.mem.eql(u8, s, "")) {
            return HostConfigIsolationEnum.EMPTY;
        }
        if (std.mem.eql(u8, s, "default")) {
            return HostConfigIsolationEnum.DEFAULT;
        }
        if (std.mem.eql(u8, s, "process")) {
            return HostConfigIsolationEnum.PROCESS;
        }
        if (std.mem.eql(u8, s, "hyperv")) {
            return HostConfigIsolationEnum.HYPERV;
        }
        return null;
    }
}

