// Image API endpoint request builders (all 18 Docker Engine Image & Build endpoints).
// Mirrors `crates.io/bollard@0.22.0/src/image.rs`.

const std = @import("std");
import { ManagedVec } from "cap:col";
import { Method } from "cap:http";
import { BollardError } from "./errors.cp";
import { DockerCredentials, DockerCredentialsHeader, RegistryCredentialEntry } from "./auth.cp";
import { escapeReferenceAlloc, QueryBuilder } from "./uri.cp";
import { BuildRequestResult, BodyType, BollardRequest, HttpHeader } from "./docker_types.cp";
import { Docker } from "./docker_client.cp";
import { ContainerCreateBody } from "./container_opts.cp";
import {
    BuilderVersion,
    ListImagesOptions,
    CreateImageOptions,
    PruneImagesOptions,
    SearchImagesOptions,
    RemoveImageOptions,
    TagImageOptions,
    PushImageOptions,
    CommitContainerOptions,
    BuildImageOptions,
    PruneBuildOptions,
    ExportImagesOptions,
    ImportImageOptions,
} from "./image_opts.cp";

/// 1. `GET /images/json` — List images.
pub fn buildListImagesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ListImagesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildGet(alloc, "/images/json", if (qs.len > 0) qs else null);
    }
    return docker.buildGet(alloc, "/images/json", null);
}

/// 2. `POST /images/create` — Pull or create an image.
pub fn buildCreateImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: CreateImageOptions?,
    root_fs: ([]const u8)?,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    const body = if (rf := root_fs) try BodyType.full(alloc, rf) else BodyType.empty();
    return docker.buildRequest(
        alloc,
        "/images/create",
        Method.POST,
        if (q := qs_owned) (if (q.len > 0) q else null) else null,
        body,
        DockerCredentialsHeader.fromAuth(credentials),
        if (root_fs != null) "application/x-tar" else null,
    );
}

/// 3. `GET /images/{name}/json` — Inspect an image.
pub fn buildInspectImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}/json", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 4. `GET /distribution/{name}/json` — Inspect an image in a remote registry.
pub fn buildInspectRegistryImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/distribution/{s}/json", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildRequest(
        alloc,
        path,
        Method.GET,
        null,
        BodyType.empty(),
        DockerCredentialsHeader.fromAuth(credentials),
        null,
    );
}

/// 5. `POST /images/prune` — Delete unused images.
pub fn buildPruneImagesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: PruneImagesOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/images/prune", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/images/prune", null, null);
}

/// 6. `GET /images/{name}/history` — Get image layer history.
pub fn buildImageHistoryRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}/history", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 7. `GET /images/search` — Search Docker Hub for images.
pub fn buildSearchImagesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: SearchImagesOptions,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildGet(alloc, "/images/search", qs);
}

/// 8. `DELETE /images/{name}` — Remove an image.
pub fn buildRemoveImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
    options: RemoveImageOptions?,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    return docker.buildRequest(
        alloc,
        path,
        Method.DELETE,
        if (q := qs_owned) (if (q.len > 0) q else null) else null,
        BodyType.empty(),
        DockerCredentialsHeader.fromAuth(credentials),
        null,
    );
}

/// 9. `POST /images/{name}/tag` — Tag an image into a repository.
pub fn buildTagImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
    options: TagImageOptions,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}/tag", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostJson(alloc, path, qs, null);
}

/// 10. `POST /images/{name}/push` — Push an image to a registry.
pub fn buildPushImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
    options: PushImageOptions?,
    credentials: DockerCredentials?,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}/push", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    return docker.buildRequest(
        alloc,
        path,
        Method.POST,
        if (q := qs_owned) (if (q.len > 0) q else null) else null,
        BodyType.empty(),
        DockerCredentialsHeader.fromAuth(credentials),
        null,
    );
}

/// 11. `POST /commit` — Create a new image from a container's changes.
pub fn buildCommitContainerRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: CommitContainerOptions,
    config: ContainerCreateBody,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = try config.toJsonAlloc(alloc);
    defer { unsafe { alloc.free(body); } }
    return docker.buildPostJson(alloc, "/commit", qs, body);
}

/// 12. `POST /build` — Build an image from a tar archive context (validates BuildKit session rule).
pub fn buildBuildImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: BuildImageOptions,
    credentials: []const RegistryCredentialEntry,
    tar_context: ([]const u8)?,
): !BuildRequestResult {
    // Enforce BuildKit session validation matching upstream bollard
    if (options.version == BuilderVersion.BuilderBuildKit && options.session == null) {
        return BuildRequestResult {
            ok: false,
            request: BollardRequest {
                method: Method.POST,
                uri: [],
                path_and_query: [],
                headers: ManagedVec<HttpHeader>.init(alloc),
                body: BodyType.empty(),
            },
            err: BollardError.missingSessionBuildkit(),
        };
    }

    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    const body = if (tc := tar_context) try BodyType.full(alloc, tc) else BodyType.empty();
    const creds_hdr = if (credentials.len > 0)
        DockerCredentialsHeader.fromConfig(credentials)
    else
        DockerCredentialsHeader.none();
    return docker.buildRequest(
        alloc,
        "/build",
        Method.POST,
        qs,
        body,
        creds_hdr,
        "application/x-tar",
    );
}

/// 13. `POST /build/prune` — Delete builder cache.
pub fn buildPruneBuildRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: PruneBuildOptions?,
): !BuildRequestResult {
    if (opts := options) {
        const qs = try opts.toQueryAlloc(alloc);
        defer { unsafe { alloc.free(qs); } }
        return docker.buildPostJson(alloc, "/build/prune", if (qs.len > 0) qs else null, null);
    }
    return docker.buildPostJson(alloc, "/build/prune", null, null);
}

/// 14. `POST /build/cancel` — Cancel an active BuildKit build by ID.
pub fn buildCancelBuildRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    build_id: []const u8,
): !BuildRequestResult {
    let qb = QueryBuilder.init();
    defer qb.deinit(alloc);
    try qb.add(alloc, "id", build_id);
    const qs = try qb.toOwnedSlice(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildPostJson(alloc, "/build/cancel", qs, null);
}

/// 15. `GET /images/{name}/get` — Export a single image as a tarball.
pub fn buildExportImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    image_name: []const u8,
): !BuildRequestResult {
    const escaped = try escapeReferenceAlloc(alloc, image_name);
    defer { unsafe { alloc.free(escaped); } }
    const path = try std.fmt.allocPrint(alloc, "/images/{s}/get", .{ escaped });
    defer { unsafe { alloc.free(path); } }
    return docker.buildGet(alloc, path, null);
}

/// 16. `GET /images/get` — Export multiple images as a single tarball.
pub fn buildExportImagesRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ExportImagesOptions,
): !BuildRequestResult {
    const qs = try options.toQueryAlloc(alloc);
    defer { unsafe { alloc.free(qs); } }
    return docker.buildGet(alloc, "/images/get", if (qs.len > 0) qs else null);
}

/// 17. `POST /images/load` — Load images from a tarball archive.
pub fn buildImportImageRequest(
    alloc: std.mem.Allocator,
    docker: *const Docker,
    options: ImportImageOptions?,
    tar_payload: []const u8,
): !BuildRequestResult {
    let qs_owned: ([]u8)? = null;
    defer if (q := qs_owned) unsafe { alloc.free(q); }
    if (opts := options) {
        qs_owned = try opts.toQueryAlloc(alloc);
    }
    return docker.buildPostBinary(
        alloc,
        "/images/load",
        if (q := qs_owned) (if (q.len > 0) q else null) else null,
        tar_payload,
        "application/x-tar",
        DockerCredentialsHeader.none(),
    );
}
