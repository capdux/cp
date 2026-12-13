// Protobuf & gRPC definitions for `provenance`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/provenance.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_PROVENANCE: []const u8 = "provenance";

