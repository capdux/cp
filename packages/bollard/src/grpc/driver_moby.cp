// BuildKit `Moby` driver: tunnels BuildKit Control gRPC over Docker Engine's `/grpc` and `/session` endpoints.
// Mirrors `crates.io/bollard@0.22.0/src/grpc/driver/moby.rs`.

const std = @import("std");
import { OwnedBytes } from "cap:col";

import { Method } from "cap:http";
import { Docker } from "../docker_client.cp";
import { BuildRequestResult, BodyType } from "../docker_types.cp";
import { DockerCredentialsHeader } from "../auth.cp";
import { GrpcError } from "./error.cp";
import { BuildkitChannel, ChannelEndpointKind, BuildkitControlClient } from "./client.cp";
import { BuildkitSession, HEADER_SESSION_UUID, HEADER_SESSION_NAME, HEADER_SESSION_SHAREDKEY, HEADER_SESSION_GRPC_METHOD } from "./session.cp";
import { DriverKind, DefinitionSolveRequest } from "./driver_types.cp";

pub const MOBY_GRPC_ENDPOINT: []const u8 = "/grpc";
pub const MOBY_SESSION_ENDPOINT: []const u8 = "/session";

/// BuildKit driver backed by the Docker daemon's embedded BuildKit engine (`docker` driver).
pub struct MobyDriver {
    pub docker: *const Docker,
    pub grpc_endpoint: []const u8 = MOBY_GRPC_ENDPOINT,
    pub session_endpoint: []const u8 = MOBY_SESSION_ENDPOINT,

    pub static fn init(docker: *const Docker): MobyDriver {
        return MobyDriver {
            docker: docker,
        };
    }

    pub fn driverKind(): DriverKind {
        return DriverKind.Moby;
    }

    /// Build the HTTP/2 `POST /grpc` upgrade request used to open a BuildKit Control gRPC channel.
    pub fn buildGrpcUpgradeRequest(alloc: std.mem.Allocator): !BuildRequestResult {
        let res = try _.docker.buildRequest(
            alloc,
            _.grpc_endpoint,
            Method.POST,
            null,
            BodyType.empty(),
            DockerCredentialsHeader.none(),
            null,
        );
        if (res.ok) {
            try res.request.setHeader(alloc, "Connection", "Upgrade");
            try res.request.setHeader(alloc, "Upgrade", "h2c");
        }
        return res;
    }

    /// Build the HTTP/2 `POST /session` upgrade request advertising exposed gRPC session methods.
    pub fn buildSessionUpgradeRequest(
        alloc: std.mem.Allocator,
        session: *const BuildkitSession,
    ): !BuildRequestResult {
        let res = try _.docker.buildRequest(
            alloc,
            _.session_endpoint,
            Method.POST,
            null,
            BodyType.empty(),
            DockerCredentialsHeader.none(),
            null,
        );
        if (!res.ok) return res;

        try res.request.setHeader(alloc, "Connection", "Upgrade");
        try res.request.setHeader(alloc, "Upgrade", "h2c");
        try res.request.setHeader(alloc, HEADER_SESSION_UUID, session.session_id);
        try res.request.setHeader(alloc, HEADER_SESSION_NAME, session.session_name);
        try res.request.setHeader(alloc, HEADER_SESSION_SHAREDKEY, session.shared_key);

        let methods = try session.exposedGrpcMethodsAlloc(alloc);
        defer methods.deinit(alloc);
        if (methods.items.len > 0) {
            let joined = OwnedBytes.init(alloc);
            let i: usize = 0;
            while (i < methods.items.len) {
                if (i > 0) try joined.appendByte(',');
                try joined.appendSlice(methods.items[i]);
                i += 1;
            }
            try res.request.setHeader(alloc, HEADER_SESSION_GRPC_METHOD, joined.items);
        }

        return res;
    }

    /// Create a `BuildkitControlClient` descriptor bound to this Moby daemon's `/grpc` endpoint.
    pub fn controlClientAlloc(alloc: std.mem.Allocator): !BuildkitControlClient {
        const uri = try std.fmt.allocPrint(alloc, "{s}://{s}{s}", .{
            _.docker.client_type.scheme(),
            _.docker.client_addr,
            _.grpc_endpoint,
        });
        defer { unsafe { alloc.free(uri); } }
        const ch = try BuildkitChannel.init(alloc, ChannelEndpointKind.DockerGrpcHijack, uri);
        return BuildkitControlClient.init(ch);
    }

    /// Validate a `DefinitionSolveRequest` for Moby driver constraints.
    pub fn validateSolveRequest(req: *const DefinitionSolveRequest): GrpcError {
        return req.validate();
    }
}
