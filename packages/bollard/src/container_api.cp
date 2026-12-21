// Container API endpoint request builders (all 29 Docker Engine Container endpoints).
// Mirrors `crates.io/bollard@0.22.0/src/container.rs`.

const std = @import("std");
import { Method } from "cap:http";
import { escapeSegmentAlloc } from "./uri.cp";
import { DockerCredentialsHeader } from "./auth.cp";
import { BuildRequestResult, BodyType } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";
import {
    ListContainersOptions,
    CreateContainerOptions,
    ContainerCreateBody,
    StartContainerOptions,
    StopContainerOptions,
    RemoveContainerOptions,
    WaitContainerOptions,
    AttachContainerOptions,
    ResizeContainerTtyOptions,
    RestartContainerOptions,
    InspectContainerOptions,
    ContainerArchiveInfoOptions,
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
    ListCheckpointsOptions,
    DeleteCheckpointOptions,
} from "./container_opts.cp";

/// 1. `GET /containers/json` — List containers.
pub fn buildListContainersRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListContainersOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/containers/json", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/containers/json", null);
}

/// 2. `POST /containers/create` — Create a container.
pub fn buildCreateContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: CreateContainerOptions?,
    config: ContainerCreateBody,
): !BuildRequestResult {
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/containers/create", if (qs.len > 0) qs else null, body);
    }
    return docker.buildPostJson(alloc, "/containers/create", null, body);
}

/// 3. `POST /containers/{id}/start` — Start a container.
pub fn buildStartContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: StartContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "start");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 4. `POST /containers/{id}/stop` — Stop a container.
pub fn buildStopContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: StopContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "stop");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 5. `DELETE /containers/{id}` — Remove a container.
pub fn buildRemoveContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: RemoveContainerOptions?,
): !BuildRequestResult {
    const path = try containerBasePathAlloc(alloc, container_name);
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildDelete(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildDelete(alloc, path, null);
}

/// 6. `POST /containers/{id}/wait` — Wait for a container to stop.
pub fn buildWaitContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: WaitContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "wait");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 7. `POST /containers/{id}/attach` — Attach to a container (HTTP upgrade to tcp).
pub fn buildAttachContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: AttachContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "attach");
    defer { unsafe { alloc.free(path); } }
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    let res = try docker.buildRequest(
        alloc,
        path,
        Method.POST,
        if (q := qs_owned) (if (q.len > 0) q else null) else null,
        BodyType.empty(),
        DockerCredentialsHeader.none(),
        null,
    );
    if (res.ok) {
        try res.request.setHeader(alloc, "Connection", "Upgrade");
        try res.request.setHeader(alloc, "Upgrade", "tcp");
    }
    return res;
}

/// 8. `GET /containers/{id}/attach/ws` — Attach to a container over WebSocket.
pub fn buildAttachContainerWebsocketRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: AttachContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "attach/ws");
    defer { unsafe { alloc.free(path); } }
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    let res = try docker.buildGet(alloc, path, if (q := qs_owned) (if (q.len > 0) q else null) else null);
    if (res.ok) {
        try res.request.setHeader(alloc, "Connection", "Upgrade");
        try res.request.setHeader(alloc, "Upgrade", "websocket");
    }
    return res;
}

/// 9. `POST /containers/{id}/resize` — Resize a container TTY.
pub fn buildResizeContainerTtyRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: ResizeContainerTtyOptions,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "resize");
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostJson(alloc, path, qs, null);
}

/// 10. `POST /containers/{id}/restart` — Restart a container.
pub fn buildRestartContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: RestartContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "restart");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 11. `GET /containers/{id}/json` — Inspect a container.
pub fn buildInspectContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: InspectContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "json");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 12. `HEAD /containers/{id}/archive` — Get archive path stat info.
pub fn buildGetContainerArchiveInfoRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: ContainerArchiveInfoOptions,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "archive");
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildHead(alloc, path, qs);
}

/// 13. `GET /containers/{id}/top` — List processes running inside a container.
pub fn buildTopProcessesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: TopOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "top");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 14. `GET /containers/{id}/logs` — Fetch container stdout/stderr logs.
pub fn buildLogsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: LogsOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "logs");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 15. `GET /containers/{id}/changes` — Get filesystem changes on a container.
pub fn buildContainerChangesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "changes");
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 16. `GET /containers/{id}/stats` — Stream or fetch container resource usage stats.
pub fn buildStatsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: StatsOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "stats");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 17. `POST /containers/{id}/kill` — Send a signal to a container.
pub fn buildKillContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: KillContainerOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "kill");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, path, if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 18. `POST /containers/{id}/update` — Update container resource configuration.
pub fn buildUpdateContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    config: ContainerUpdateBody,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "update");
    defer { unsafe { alloc.free(path); } }
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}

/// 19. `POST /containers/{id}/rename` — Rename a container.
pub fn buildRenameContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: RenameContainerOptions,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "rename");
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostJson(alloc, path, qs, null);
}

/// 20. `POST /containers/{id}/pause` — Pause a container.
pub fn buildPauseContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "pause");
    defer { unsafe { alloc.free(path); } }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 21. `POST /containers/{id}/unpause` — Unpause a container.
pub fn buildUnpauseContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "unpause");
    defer { unsafe { alloc.free(path); } }
    return docker.buildPostJson(alloc, path, null, null);
}

/// 22. `POST /containers/prune` — Delete stopped containers.
pub fn buildPruneContainersRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: PruneContainersOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/containers/prune", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/containers/prune", null, null);
}

/// 23. `PUT /containers/{id}/archive` — Extract a tar archive into a container directory.
pub fn buildUploadToContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: UploadToContainerOptions,
    tar_payload: []const u8,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "archive");
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPutBinary(alloc, path, qs, tar_payload, "application/x-tar");
}

/// 24. `GET /containers/{id}/archive` — Download a tar archive of a container path.
pub fn buildDownloadFromContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: DownloadFromContainerOptions,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "archive");
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildGet(alloc, path, qs);
}

/// 25. `GET /containers/{id}/export` — Export container filesystem as a tar archive.
pub fn buildExportContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "export");
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 26. `POST /containers/{id}/checkpoints` — Create a CRIU checkpoint.
pub fn buildCreateCheckpointRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: CreateCheckpointOptions,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "checkpoints");
    defer { unsafe { alloc.free(path); } }
    const body = try options.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, path, null, body);
}

/// 27. `GET /containers/{id}/checkpoints` — List CRIU checkpoints.
pub fn buildListCheckpointsRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    options: ListCheckpointsOptions?,
): !BuildRequestResult {
    const path = try containerSubPathAlloc(alloc, container_name, "checkpoints");
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, path, null);
}

/// 28. `DELETE /containers/{id}/checkpoints/{checkpoint_id}` — Delete a CRIU checkpoint.
pub fn buildDeleteCheckpointRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    container_name: []const u8,
    checkpoint_id: []const u8,
    options: DeleteCheckpointOptions?,
): !BuildRequestResult {
    const esc_c = try escapeSegmentAlloc(alloc, container_name);
    defer { unsafe { alloc.free(esc_c); } }
    const esc_cp = try escapeSegmentAlloc(alloc, checkpoint_id);
    defer { unsafe { alloc.free(esc_cp); } }
    const path = try std.fmt.allocPrint(alloc, "/containers/{s}/checkpoints/{s}", .{ esc_c, esc_cp });
    defer { unsafe { alloc.free(path); } }
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildDelete(alloc, path, if (qs.len > 0) qs else null);
    }
    return docker.buildDelete(alloc, path, null);
}

fn containerBasePathAlloc(alloc: std.mem.Allocator, container_name: []const u8): ![]u8 {
    const escaped = try escapeSegmentAlloc(alloc, container_name);
    defer { unsafe { alloc.free(escaped); } }
    return std.fmt.allocPrint(alloc, "/containers/{s}", .{ escaped });
}

fn containerSubPathAlloc(alloc: std.mem.Allocator, container_name: []const u8, suffix: []const u8): ![]u8 {
    const escaped = try escapeSegmentAlloc(alloc, container_name);
    defer { unsafe { alloc.free(escaped); } }
    return std.fmt.allocPrint(alloc, "/containers/{s}/{s}", .{ escaped, suffix });
}
