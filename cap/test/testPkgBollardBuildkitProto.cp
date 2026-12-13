// cap/test/testPkgBollardBuildkitProto.cp — Comprehensive test suite for packages/bollard-buildkit-proto (crates.io/bollard-buildkit-proto@0.10.0)

const std = @import("std");
import {
    BUILDKIT_PROTO_VERSION,
    WireType,
    ProtoWriter,
    ProtoReader,
    GrpcFrame,
    zigzagEncode64,
    zigzagDecode64,
    HealthHealthCheckResponseServingStatus,
    HealthHealthCheckRequest,
    HealthHealthCheckResponse,
    RPCS_GRPC_HEALTH_V1,
    SecretsGetSecretRequest,
    ControlSolveRequest,
    RPCS_MOBY_BUILDKIT_V1,
    RPCS_MOBY_BUILDKIT_V1_FRONTEND,
    RPCS_MOBY_FILESYNC_V1,
    LlbOp,
    LlbOpMetadata,
} from "../../packages/bollard-buildkit-proto/src/index.cp";

fn assertTrue(cond: bool, msg: []const u8) {
    if (!cond) {
        std.debug.print("FAIL: {s}\n", .{msg});
        std.process.exit(1);
    }
}

fn testProtoWireAndGrpcFrame(alloc: std.mem.Allocator): !void {
    assertTrue(std.mem.eql(u8, BUILDKIT_PROTO_VERSION, "0.10.0"), "proto version");

    // ZigZag roundtrip
    assertTrue(zigzagEncode64(0) == 0, "zigzag 0");
    assertTrue(zigzagEncode64(-1) == 1, "zigzag -1");
    assertTrue(zigzagEncode64(1) == 2, "zigzag 1");
    assertTrue(zigzagDecode64(zigzagEncode64(-123456789)) == -123456789, "zigzag roundtrip");

    // ProtoWriter / ProtoReader roundtrip
    let w = ProtoWriter.init();
    defer w.deinit(alloc);
    try w.writeStringField(alloc, 1, "buildkit.v1");
    try w.writeInt64Field(alloc, 2, 4242);
    try w.writeBoolField(alloc, 3, true);
    try w.writeFixed32Field(alloc, 4, 0xDEADBEEF);
    try w.writeFixed64Field(alloc, 5, 0x0102030405060708);

    const bytes = try w.toOwnedSlice(alloc);
    defer alloc.free(bytes);

    let r = ProtoReader.init(bytes);
    const t1 = try r.readTag();
    assertTrue(t1.field_number == 1 && t1.wire_type == WireType.LengthDelimited, "tag 1");
    const s1 = try r.readBytes();
    assertTrue(std.mem.eql(u8, s1, "buildkit.v1"), "field 1 string");

    const t2 = try r.readTag();
    assertTrue(t2.field_number == 2 && t2.wire_type == WireType.Varint, "tag 2");
    assertTrue((try r.readVarint()) == 4242, "field 2 int64");

    const t3 = try r.readTag();
    assertTrue(t3.field_number == 3 && t3.wire_type == WireType.Varint, "tag 3");
    assertTrue((try r.readVarint()) == 1, "field 3 bool");

    const t4 = try r.readTag();
    assertTrue(t4.field_number == 4 && t4.wire_type == WireType.Fixed32, "tag 4");
    assertTrue((try r.readFixed32()) == 0xDEADBEEF, "field 4 fixed32");

    const t5 = try r.readTag();
    assertTrue(t5.field_number == 5 && t5.wire_type == WireType.Fixed64, "tag 5");
    assertTrue((try r.readFixed64()) == 0x0102030405060708, "field 5 fixed64");
    assertTrue(r.isEof(), "reader at eof");

    // gRPC 5-byte frame roundtrip
    const frame_bytes = try GrpcFrame.encodeAlloc(alloc, false, bytes);
    defer alloc.free(frame_bytes);
    const decoded = try GrpcFrame.decode(frame_bytes);
    assertTrue(!decoded.compressed, "frame uncompressed");
    assertTrue(std.mem.eql(u8, decoded.payload, bytes), "frame payload exact match");
}

fn testBuildKitMessagesAndRpcs(alloc: std.mem.Allocator): !void {
    // Health check enum & request encoding
    assertTrue(HealthHealthCheckResponseServingStatus.Serving.toI32() == 1, "Serving == 1");
    assertTrue(HealthHealthCheckResponseServingStatus.fromI32(2).? == HealthHealthCheckResponseServingStatus.NotServing, "fromI32 2");

    let hreq = HealthHealthCheckRequest.default();
    hreq.service = "moby.buildkit.v1.Control";
    const hbytes = try hreq.encodeMinimalAlloc(alloc);
    defer alloc.free(hbytes);
    assertTrue(hbytes.len > 0, "HealthCheckRequest encoded non-empty");

    let hr = ProtoReader.init(hbytes);
    const ht = try hr.readTag();
    assertTrue(ht.field_number == 1, "HealthCheckRequest field 1");
    const hsvc = try hr.readBytes();
    assertTrue(std.mem.eql(u8, hsvc, "moby.buildkit.v1.Control"), "HealthCheckRequest service decoded");

    // Control SolveRequest & Secrets & LLB messages
    let sreq = ControlSolveRequest.default();
    sreq.ref_ = "solve-ref-001";
    sreq.frontend = "dockerfile.v0";
    const sbytes = try sreq.encodeMinimalAlloc(alloc);
    defer alloc.free(sbytes);
    assertTrue(sbytes.len > 10, "SolveRequest encoded");
    assertTrue(std.mem.eql(u8, ControlSolveRequest.protoFullName(), "moby.buildkit.v1.SolveRequest"), "SolveRequest full name");

    let sec = SecretsGetSecretRequest.default();
    sec.id = "my-secret";
    const sec_bytes = try sec.encodeMinimalAlloc(alloc);
    defer alloc.free(sec_bytes);
    assertTrue(sec_bytes.len > 0, "GetSecretRequest encoded");

    const op = LlbOp.default();
    * = op;
    assertTrue(LlbOp.fieldCount() > 0, "LlbOp fieldCount > 0");
    assertTrue(LlbOpMetadata.fieldCount() > 0, "LlbOpMetadata fieldCount > 0");

    // gRPC service descriptors
    assertTrue(RPCS_GRPC_HEALTH_V1.len >= 2, "health rpcs >= 2");
    assertTrue(RPCS_MOBY_BUILDKIT_V1.len >= 5, "buildkit control rpcs >= 5");
    assertTrue(RPCS_MOBY_BUILDKIT_V1_FRONTEND.len >= 3, "frontend rpcs >= 3");
    assertTrue(RPCS_MOBY_FILESYNC_V1.len >= 2, "filesync rpcs >= 2");

    let found_solve = false;
    for (rpc of RPCS_MOBY_BUILDKIT_V1) {
        if (std.mem.eql(u8, rpc.path, "/moby.buildkit.v1.Control/Solve")) {
            found_solve = true;
        }
    }
    assertTrue(found_solve, "found /moby.buildkit.v1.Control/Solve");
}

pub fn main(): !void {
    const alloc = std.heap.page_allocator;
    try testProtoWireAndGrpcFrame(alloc);
    try testBuildKitMessagesAndRpcs(alloc);
    std.debug.print("PASS: testPkgBollardBuildkitProto (2/2 test groups passed)\n", .{});
}
