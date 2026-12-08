// Fluent option and request-body builders for Docker Container Engine API operations.
// Mirrors `bollard::query_parameters::*Container*OptionsBuilder` in `bollard@0.22.0`.

const std = @import("std");
import { FilterEntry, StringPair } from "./docker_types.cp";
import {
    ListContainersOptions,
    CreateContainerOptions,
    ContainerCreateBody,
    HostConfig,
    RestartPolicy,
    StartContainerOptions,
    StopContainerOptions,
    RemoveContainerOptions,
    WaitContainerOptions,
    AttachContainerOptions,
    ResizeContainerTtyOptions,
    RestartContainerOptions,
    InspectContainerOptions,
    TopOptions,
    LogsOptions,
    StatsOptions,
    KillContainerOptions,
    ContainerUpdateBody,
    RenameContainerOptions,
    PruneContainersOptions,
    UploadToContainerOptions,
    DownloadFromContainerOptions,
    CreateCheckpointOptions,
} from "./container_opts.cp";

/// Fluent builder for `ListContainersOptions`.
pub struct ListContainersOptionsBuilder {
    pub opts: ListContainersOptions = ListContainersOptions {},

    pub static fn init(): ListContainersOptionsBuilder {
        return ListContainersOptionsBuilder {};
    }

    pub fn all(val: bool): ListContainersOptionsBuilder {
        let next = ListContainersOptionsBuilder { opts: _.opts };
        next.opts.all = val;
        return next;
    }

    pub fn limit(val: i64): ListContainersOptionsBuilder {
        let next = ListContainersOptionsBuilder { opts: _.opts };
        next.opts.limit = val;
        return next;
    }

    pub fn size(val: bool): ListContainersOptionsBuilder {
        let next = ListContainersOptionsBuilder { opts: _.opts };
        next.opts.size = val;
        return next;
    }

    pub fn filters(val: []const FilterEntry): ListContainersOptionsBuilder {
        let next = ListContainersOptionsBuilder { opts: _.opts };
        next.opts.filters = val;
        return next;
    }

    pub fn build(): ListContainersOptions {
        return _.opts;
    }
}

/// Fluent builder for `CreateContainerOptions`.
pub struct CreateContainerOptionsBuilder {
    pub opts: CreateContainerOptions = CreateContainerOptions {},

    pub static fn init(): CreateContainerOptionsBuilder {
        return CreateContainerOptionsBuilder {};
    }

    pub fn name(val: []const u8): CreateContainerOptionsBuilder {
        let next = CreateContainerOptionsBuilder { opts: _.opts };
        next.opts.name = val;
        return next;
    }

    pub fn platform(val: []const u8): CreateContainerOptionsBuilder {
        let next = CreateContainerOptionsBuilder { opts: _.opts };
        next.opts.platform = val;
        return next;
    }

    pub fn build(): CreateContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `HostConfig`.
pub struct HostConfigBuilder {
    pub cfg: HostConfig = HostConfig {},

    pub static fn init(): HostConfigBuilder {
        return HostConfigBuilder {};
    }

    pub fn binds(val: []const []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.binds = val;
        return next;
    }

    pub fn networkMode(val: []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.network_mode = val;
        return next;
    }

    pub fn restartPolicy(name: []const u8, max_retries: i64?): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.restart_policy = RestartPolicy { name: name, maximum_retry_count: max_retries };
        return next;
    }

    pub fn autoRemove(val: bool): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.auto_remove = val;
        return next;
    }

    pub fn privileged(val: bool): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.privileged = val;
        return next;
    }

    pub fn readonlyRootfs(val: bool): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.readonly_rootfs = val;
        return next;
    }

    pub fn publishAllPorts(val: bool): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.publish_all_ports = val;
        return next;
    }

    pub fn memory(bytes: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.memory = bytes;
        return next;
    }

    pub fn memorySwap(bytes: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.memory_swap = bytes;
        return next;
    }

    pub fn nanoCpus(val: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.nano_cpus = val;
        return next;
    }

    pub fn cpuShares(val: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.cpu_shares = val;
        return next;
    }

    pub fn pidsLimit(val: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.pids_limit = val;
        return next;
    }

    pub fn shmSize(bytes: i64): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.shm_size = bytes;
        return next;
    }

    pub fn runtime(val: []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.runtime = val;
        return next;
    }

    pub fn initProcess(val: bool): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.init = val;
        return next;
    }

    pub fn extraHosts(val: []const []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.extra_hosts = val;
        return next;
    }

    pub fn dns(val: []const []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.dns = val;
        return next;
    }

    pub fn capAdd(val: []const []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.cap_add = val;
        return next;
    }

    pub fn capDrop(val: []const []const u8): HostConfigBuilder {
        let next = HostConfigBuilder { cfg: _.cfg };
        next.cfg.cap_drop = val;
        return next;
    }

    pub fn build(): HostConfig {
        return _.cfg;
    }
}

/// Fluent builder for `ContainerCreateBody`.
pub struct ContainerCreateBodyBuilder {
    pub body: ContainerCreateBody = ContainerCreateBody {},

    pub static fn init(): ContainerCreateBodyBuilder {
        return ContainerCreateBodyBuilder {};
    }

    pub fn image(val: []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.image = val;
        return next;
    }

    pub fn hostname(val: []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.hostname = val;
        return next;
    }

    pub fn user(val: []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.user = val;
        return next;
    }

    pub fn workingDir(val: []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.working_dir = val;
        return next;
    }

    pub fn tty(val: bool): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.tty = val;
        return next;
    }

    pub fn openStdin(val: bool): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.open_stdin = val;
        return next;
    }

    pub fn attachStdio(stdin_flag: bool, stdout_flag: bool, stderr_flag: bool): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.attach_stdin = stdin_flag;
        next.body.attach_stdout = stdout_flag;
        next.body.attach_stderr = stderr_flag;
        return next;
    }

    pub fn cmd(val: []const []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.cmd = val;
        return next;
    }

    pub fn entrypoint(val: []const []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.entrypoint = val;
        return next;
    }

    pub fn env(val: []const []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.env = val;
        return next;
    }

    pub fn labels(val: []const StringPair): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.labels = val;
        return next;
    }

    pub fn stopSignal(val: []const u8): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.stop_signal = val;
        return next;
    }

    pub fn stopTimeout(secs: i64): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.stop_timeout = secs;
        return next;
    }

    pub fn hostConfig(hc: HostConfig): ContainerCreateBodyBuilder {
        let next = ContainerCreateBodyBuilder { body: _.body };
        next.body.host_config = hc;
        return next;
    }

    pub fn build(): ContainerCreateBody {
        return _.body;
    }
}

/// Fluent builder for `StopContainerOptions`.
pub struct StopContainerOptionsBuilder {
    pub opts: StopContainerOptions = StopContainerOptions {},

    pub static fn init(): StopContainerOptionsBuilder {
        return StopContainerOptionsBuilder {};
    }

    pub fn signal(val: []const u8): StopContainerOptionsBuilder {
        let next = StopContainerOptionsBuilder { opts: _.opts };
        next.opts.signal = val;
        return next;
    }

    pub fn timeout(secs: i64): StopContainerOptionsBuilder {
        let next = StopContainerOptionsBuilder { opts: _.opts };
        next.opts.t = secs;
        return next;
    }

    pub fn build(): StopContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `RemoveContainerOptions`.
pub struct RemoveContainerOptionsBuilder {
    pub opts: RemoveContainerOptions = RemoveContainerOptions {},

    pub static fn init(): RemoveContainerOptionsBuilder {
        return RemoveContainerOptionsBuilder {};
    }

    pub fn volumes(val: bool): RemoveContainerOptionsBuilder {
        let next = RemoveContainerOptionsBuilder { opts: _.opts };
        next.opts.v = val;
        return next;
    }

    pub fn force(val: bool): RemoveContainerOptionsBuilder {
        let next = RemoveContainerOptionsBuilder { opts: _.opts };
        next.opts.force = val;
        return next;
    }

    pub fn link(val: bool): RemoveContainerOptionsBuilder {
        let next = RemoveContainerOptionsBuilder { opts: _.opts };
        next.opts.link = val;
        return next;
    }

    pub fn build(): RemoveContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `AttachContainerOptions`.
pub struct AttachContainerOptionsBuilder {
    pub opts: AttachContainerOptions = AttachContainerOptions {},

    pub static fn init(): AttachContainerOptionsBuilder {
        return AttachContainerOptionsBuilder {};
    }

    pub fn detachKeys(val: []const u8): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.detach_keys = val;
        return next;
    }

    pub fn logs(val: bool): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.logs = val;
        return next;
    }

    pub fn stream(val: bool): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.stream = val;
        return next;
    }

    pub fn stdin(val: bool): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.stdin = val;
        return next;
    }

    pub fn stdout(val: bool): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.stdout = val;
        return next;
    }

    pub fn stderr(val: bool): AttachContainerOptionsBuilder {
        let next = AttachContainerOptionsBuilder { opts: _.opts };
        next.opts.stderr = val;
        return next;
    }

    pub fn build(): AttachContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `LogsOptions`.
pub struct LogsOptionsBuilder {
    pub opts: LogsOptions = LogsOptions {},

    pub static fn init(): LogsOptionsBuilder {
        return LogsOptionsBuilder {};
    }

    pub fn follow(val: bool): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.follow = val;
        return next;
    }

    pub fn stdout(val: bool): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.stdout = val;
        return next;
    }

    pub fn stderr(val: bool): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.stderr = val;
        return next;
    }

    pub fn since(ts: i64): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.since = ts;
        return next;
    }

    pub fn until(ts: i64): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.until = ts;
        return next;
    }

    pub fn timestamps(val: bool): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.timestamps = val;
        return next;
    }

    pub fn tail(val: []const u8): LogsOptionsBuilder {
        let next = LogsOptionsBuilder { opts: _.opts };
        next.opts.tail = val;
        return next;
    }

    pub fn build(): LogsOptions {
        return _.opts;
    }
}

/// Fluent builder for `StatsOptions`.
pub struct StatsOptionsBuilder {
    pub opts: StatsOptions = StatsOptions {},

    pub static fn init(): StatsOptionsBuilder {
        return StatsOptionsBuilder {};
    }

    pub fn stream(val: bool): StatsOptionsBuilder {
        let next = StatsOptionsBuilder { opts: _.opts };
        next.opts.stream = val;
        return next;
    }

    pub fn oneShot(val: bool): StatsOptionsBuilder {
        let next = StatsOptionsBuilder { opts: _.opts };
        next.opts.one_shot = val;
        return next;
    }

    pub fn build(): StatsOptions {
        return _.opts;
    }
}

/// Fluent builder for `UploadToContainerOptions`.
pub struct UploadToContainerOptionsBuilder {
    pub opts: UploadToContainerOptions = UploadToContainerOptions {},

    pub static fn init(path: []const u8): UploadToContainerOptionsBuilder {
        return UploadToContainerOptionsBuilder {
            opts: UploadToContainerOptions { path: path },
        };
    }

    pub fn noOverwriteDirNonDir(val: bool): UploadToContainerOptionsBuilder {
        let next = UploadToContainerOptionsBuilder { opts: _.opts };
        next.opts.no_overwrite_dir_non_dir = val;
        return next;
    }

    pub fn copyUidGid(val: bool): UploadToContainerOptionsBuilder {
        let next = UploadToContainerOptionsBuilder { opts: _.opts };
        next.opts.copy_uid_gid = val;
        return next;
    }

    pub fn build(): UploadToContainerOptions {
        return _.opts;
    }
}

/// Fluent builder for `CreateCheckpointOptions`.
pub struct CreateCheckpointOptionsBuilder {
    pub opts: CreateCheckpointOptions,

    pub static fn init(checkpoint_id: []const u8): CreateCheckpointOptionsBuilder {
        return CreateCheckpointOptionsBuilder {
            opts: CreateCheckpointOptions { checkpoint_id: checkpoint_id },
        };
    }

    pub fn checkpointDir(val: []const u8): CreateCheckpointOptionsBuilder {
        let next = CreateCheckpointOptionsBuilder { opts: _.opts };
        next.opts.checkpoint_dir = val;
        return next;
    }

    pub fn exit(val: bool): CreateCheckpointOptionsBuilder {
        let next = CreateCheckpointOptionsBuilder { opts: _.opts };
        next.opts.exit = val;
        return next;
    }

    pub fn build(): CreateCheckpointOptions {
        return _.opts;
    }
}
