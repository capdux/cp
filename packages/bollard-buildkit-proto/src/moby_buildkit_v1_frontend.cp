// Protobuf & gRPC definitions for `moby.buildkit.v1.frontend`
// 1:1 port from crates.io/bollard-buildkit-proto@0.10.0/src/generated/moby.buildkit.v1.frontend.rs

const std = @import("std");
import { ProtoKeyValue, GrpcMethodDescriptor, ProtoWriter } from "./proto_wire.cp";

pub const PACKAGE_MOBY_BUILDKIT_V1_FRONTEND: []const u8 = "moby.buildkit.v1.frontend";

pub enum FrontendResultResult {
    RefDeprecated,
    RefsDeprecated,
    Ref,
    Refs,

    pub static fn default(): FrontendResultResult {
        return FrontendResultResult.RefDeprecated;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FrontendResultResult.RefDeprecated => return 0,
            FrontendResultResult.RefsDeprecated => return 1,
            FrontendResultResult.Ref => return 2,
            FrontendResultResult.Refs => return 3,
        }
    }

    pub static fn fromI32(val: i32): FrontendResultResult? {
        switch (val) {
            0 => return FrontendResultResult.RefDeprecated,
            1 => return FrontendResultResult.RefsDeprecated,
            2 => return FrontendResultResult.Ref,
            3 => return FrontendResultResult.Refs,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FrontendResultResult.RefDeprecated => return "RefDeprecated",
            FrontendResultResult.RefsDeprecated => return "RefsDeprecated",
            FrontendResultResult.Ref => return "Ref",
            FrontendResultResult.Refs => return "Refs",
        }
    }
}

pub enum FrontendChecksumRequestChecksumAlgo {
    Sha256,
    Sha384,
    Sha512,

    pub static fn default(): FrontendChecksumRequestChecksumAlgo {
        return FrontendChecksumRequestChecksumAlgo.Sha256;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FrontendChecksumRequestChecksumAlgo.Sha256 => return 0,
            FrontendChecksumRequestChecksumAlgo.Sha384 => return 1,
            FrontendChecksumRequestChecksumAlgo.Sha512 => return 2,
        }
    }

    pub static fn fromI32(val: i32): FrontendChecksumRequestChecksumAlgo? {
        switch (val) {
            0 => return FrontendChecksumRequestChecksumAlgo.Sha256,
            1 => return FrontendChecksumRequestChecksumAlgo.Sha384,
            2 => return FrontendChecksumRequestChecksumAlgo.Sha512,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FrontendChecksumRequestChecksumAlgo.Sha256 => return "Sha256",
            FrontendChecksumRequestChecksumAlgo.Sha384 => return "Sha384",
            FrontendChecksumRequestChecksumAlgo.Sha512 => return "Sha512",
        }
    }
}

pub enum FrontendExecMessageInput {
    Init,
    File,
    Resize,
    Started,
    Exit,
    Done,
    Signal,

    pub static fn default(): FrontendExecMessageInput {
        return FrontendExecMessageInput.Init;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FrontendExecMessageInput.Init => return 0,
            FrontendExecMessageInput.File => return 1,
            FrontendExecMessageInput.Resize => return 2,
            FrontendExecMessageInput.Started => return 3,
            FrontendExecMessageInput.Exit => return 4,
            FrontendExecMessageInput.Done => return 5,
            FrontendExecMessageInput.Signal => return 6,
        }
    }

    pub static fn fromI32(val: i32): FrontendExecMessageInput? {
        switch (val) {
            0 => return FrontendExecMessageInput.Init,
            1 => return FrontendExecMessageInput.File,
            2 => return FrontendExecMessageInput.Resize,
            3 => return FrontendExecMessageInput.Started,
            4 => return FrontendExecMessageInput.Exit,
            5 => return FrontendExecMessageInput.Done,
            6 => return FrontendExecMessageInput.Signal,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FrontendExecMessageInput.Init => return "Init",
            FrontendExecMessageInput.File => return "File",
            FrontendExecMessageInput.Resize => return "Resize",
            FrontendExecMessageInput.Started => return "Started",
            FrontendExecMessageInput.Exit => return "Exit",
            FrontendExecMessageInput.Done => return "Done",
            FrontendExecMessageInput.Signal => return "Signal",
        }
    }
}

pub enum FrontendAttestationKind {
    InToto,
    Bundle,

    pub static fn default(): FrontendAttestationKind {
        return FrontendAttestationKind.InToto;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FrontendAttestationKind.InToto => return 0,
            FrontendAttestationKind.Bundle => return 1,
        }
    }

    pub static fn fromI32(val: i32): FrontendAttestationKind? {
        switch (val) {
            0 => return FrontendAttestationKind.InToto,
            1 => return FrontendAttestationKind.Bundle,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FrontendAttestationKind.InToto => return "InToto",
            FrontendAttestationKind.Bundle => return "Bundle",
        }
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub enum FrontendInTotoSubjectKind {
    Self_,
    Raw,

    pub static fn default(): FrontendInTotoSubjectKind {
        return FrontendInTotoSubjectKind.Self_;
    }

    pub fn toI32(): i32 {
        switch (_) {
            FrontendInTotoSubjectKind.Self_ => return 0,
            FrontendInTotoSubjectKind.Raw => return 1,
        }
    }

    pub static fn fromI32(val: i32): FrontendInTotoSubjectKind? {
        switch (val) {
            0 => return FrontendInTotoSubjectKind.Self_,
            1 => return FrontendInTotoSubjectKind.Raw,
            else => return null,
        }
    }

    pub fn asStrName(): []const u8 {
        switch (_) {
            FrontendInTotoSubjectKind.Self_ => return "Self_",
            FrontendInTotoSubjectKind.Raw => return "Raw",
        }
    }
}

pub struct FrontendResult {
    pub metadata: []const ProtoKeyValue;
    /// 11 was used during development and is reserved for old attestation format
    pub attestations: []const ProtoKeyValue;
    pub result: ([]const u8)?;

    pub static fn default(): FrontendResult {
        return FrontendResult{
            .metadata = &.{},
            .attestations = &.{},
            .result = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Result";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendRefMapDeprecated {
    pub refs: []const ProtoKeyValue;

    pub static fn default(): FrontendRefMapDeprecated {
        return FrontendRefMapDeprecated{
            .refs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.RefMapDeprecated";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendRef {
    pub id: []const u8;
    pub def: ([]const u8)?;

    pub static fn default(): FrontendRef {
        return FrontendRef{
            .id = "",
            .def = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Ref";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendRefMap {
    pub refs: []const ProtoKeyValue;

    pub static fn default(): FrontendRefMap {
        return FrontendRefMap{
            .refs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.RefMap";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendAttestations {
    pub attestation: []const []const u8;

    pub static fn default(): FrontendAttestations {
        return FrontendAttestations{
            .attestation = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Attestations";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendAttestation {
    pub kind: i32;
    pub metadata: []const ProtoKeyValue;
    pub ref_: ([]const u8)?;
    pub path: []const u8;
    pub in_toto_predicate_type: []const u8;
    pub in_toto_subjects: []const []const u8;

    pub static fn default(): FrontendAttestation {
        return FrontendAttestation{
            .kind = 0,
            .metadata = &.{},
            .ref_ = null,
            .path = "",
            .in_toto_predicate_type = "",
            .in_toto_subjects = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Attestation";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.kind);
        try w.writeStringField(alloc, 4, _.path);
        try w.writeStringField(alloc, 5, _.in_toto_predicate_type);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendInTotoSubject {
    pub kind: i32;
    pub digest: []const []const u8;
    pub name: []const u8;

    pub static fn default(): FrontendInTotoSubject {
        return FrontendInTotoSubject{
            .kind = 0,
            .digest = &.{},
            .name = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.InTotoSubject";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.kind);
        try w.writeStringField(alloc, 3, _.name);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReturnRequest {
    pub result: ([]const u8)?;
    pub error_: ([]const u8)?;

    pub static fn default(): FrontendReturnRequest {
        return FrontendReturnRequest{
            .result = null,
            .error_ = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReturnRequest";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReturnResponse {
    pub definitions: []const ProtoKeyValue;

    pub static fn default(): FrontendReturnResponse {
        return FrontendReturnResponse{
            .definitions = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReturnResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveImageConfigRequest {
    pub ref_: []const u8;
    pub platform: ([]const u8)?;
    pub resolve_mode: []const u8;
    pub log_name: []const u8;
    pub resolver_type: i32;
    pub session_id: []const u8;
    pub store_id: []const u8;
    pub source_policies: []const []const u8;

    pub static fn default(): FrontendResolveImageConfigRequest {
        return FrontendResolveImageConfigRequest{
            .ref_ = "",
            .platform = null,
            .resolve_mode = "",
            .log_name = "",
            .resolver_type = 0,
            .session_id = "",
            .store_id = "",
            .source_policies = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveImageConfigRequest";
    }

    pub static fn fieldCount(): usize {
        return 8;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 3, _.resolve_mode);
        try w.writeStringField(alloc, 4, _.log_name);
        try w.writeInt32Field(alloc, 5, _.resolver_type);
        try w.writeStringField(alloc, 6, _.session_id);
        try w.writeStringField(alloc, 7, _.store_id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveImageConfigResponse {
    pub digest: []const u8;
    pub config: []const u8;
    pub ref_: []const u8;

    pub static fn default(): FrontendResolveImageConfigResponse {
        return FrontendResolveImageConfigResponse{
            .digest = "",
            .config = "",
            .ref_ = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveImageConfigResponse";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeStringField(alloc, 2, _.config);
        try w.writeStringField(alloc, 3, _.ref_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceMetaRequest {
    pub source: ([]const u8)?;
    pub platform: ([]const u8)?;
    pub log_name: []const u8;
    pub resolve_mode: []const u8;
    pub git: ([]const u8)?;
    pub image: ([]const u8)?;
    pub http: ([]const u8)?;
    pub source_policies: []const []const u8;

    pub static fn default(): FrontendResolveSourceMetaRequest {
        return FrontendResolveSourceMetaRequest{
            .source = null,
            .platform = null,
            .log_name = "",
            .resolve_mode = "",
            .git = null,
            .image = null,
            .http = null,
            .source_policies = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceMetaRequest";
    }

    pub static fn fieldCount(): usize {
        return 8;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 3, _.log_name);
        try w.writeStringField(alloc, 4, _.resolve_mode);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceMetaResponse {
    pub source: ([]const u8)?;
    pub image: ([]const u8)?;
    pub git: ([]const u8)?;
    pub http: ([]const u8)?;

    pub static fn default(): FrontendResolveSourceMetaResponse {
        return FrontendResolveSourceMetaResponse{
            .source = null,
            .image = null,
            .git = null,
            .http = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceMetaResponse";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceImageRequest {
    pub no_config: bool;
    pub attestation_chain: bool;
    pub resolve_attestations: []const []const u8;

    pub static fn default(): FrontendResolveSourceImageRequest {
        return FrontendResolveSourceImageRequest{
            .no_config = false,
            .attestation_chain = false,
            .resolve_attestations = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceImageRequest";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.no_config);
        try w.writeBoolField(alloc, 2, _.attestation_chain);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendAttestationChain {
    pub root: []const u8;
    pub image_manifest: []const u8;
    pub attestation_manifest: []const u8;
    pub signature_manifests: []const []const u8;
    pub blobs: []const ProtoKeyValue;

    pub static fn default(): FrontendAttestationChain {
        return FrontendAttestationChain{
            .root = "",
            .image_manifest = "",
            .attestation_manifest = "",
            .signature_manifests = &.{},
            .blobs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.AttestationChain";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.root);
        try w.writeStringField(alloc, 2, _.image_manifest);
        try w.writeStringField(alloc, 3, _.attestation_manifest);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceImageResponse {
    pub digest: []const u8;
    pub config: []const u8;
    pub attestation_chain: ([]const u8)?;

    pub static fn default(): FrontendResolveSourceImageResponse {
        return FrontendResolveSourceImageResponse{
            .digest = "",
            .config = "",
            .attestation_chain = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceImageResponse";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeStringField(alloc, 2, _.config);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceGitRequest {
    /// Return full commit and tag object bytes.
    pub return_object: bool;

    pub static fn default(): FrontendResolveSourceGitRequest {
        return FrontendResolveSourceGitRequest{
            .return_object = false,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceGitRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 1, _.return_object);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceGitResponse {
    pub checksum: []const u8;
    pub ref_: []const u8;
    pub commit_checksum: []const u8;
    pub commit_object: []const u8;
    pub tag_object: []const u8;

    pub static fn default(): FrontendResolveSourceGitResponse {
        return FrontendResolveSourceGitResponse{
            .checksum = "",
            .ref_ = "",
            .commit_checksum = "",
            .commit_object = "",
            .tag_object = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceGitResponse";
    }

    pub static fn fieldCount(): usize {
        return 5;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.checksum);
        try w.writeStringField(alloc, 2, _.ref_);
        try w.writeStringField(alloc, 3, _.commit_checksum);
        try w.writeStringField(alloc, 4, _.commit_object);
        try w.writeStringField(alloc, 5, _.tag_object);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceHttpResponse {
    pub checksum: []const u8;
    pub filename: []const u8;
    pub last_modified: ([]const u8)?;
    pub checksum_response: ([]const u8)?;

    pub static fn default(): FrontendResolveSourceHttpResponse {
        return FrontendResolveSourceHttpResponse{
            .checksum = "",
            .filename = "",
            .last_modified = null,
            .checksum_response = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceHttpResponse";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.checksum);
        try w.writeStringField(alloc, 2, _.filename);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResolveSourceHttpRequest {
    pub checksum_request: ([]const u8)?;

    pub static fn default(): FrontendResolveSourceHttpRequest {
        return FrontendResolveSourceHttpRequest{
            .checksum_request = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResolveSourceHttpRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendChecksumRequest {
    pub algo: i32;
    pub suffix: []const u8;

    pub static fn default(): FrontendChecksumRequest {
        return FrontendChecksumRequest{
            .algo = 0,
            .suffix = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ChecksumRequest";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt32Field(alloc, 1, _.algo);
        try w.writeStringField(alloc, 2, _.suffix);
        return try w.toOwnedSlice(alloc);
    }
}

/// String value of the enum field names used in the ProtoBuf definition.
/// 
/// The values are not transformed in any way and thus are considered stable
/// (if the ProtoBuf definition does not change) and safe for programmatic use.
/// Creates an enum from field names used in the ProtoBuf definition.
pub struct FrontendChecksumResponse {
    pub digest: []const u8;
    pub suffix: []const u8;

    pub static fn default(): FrontendChecksumResponse {
        return FrontendChecksumResponse{
            .digest = "",
            .suffix = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ChecksumResponse";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeStringField(alloc, 2, _.suffix);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendSolveRequest {
    pub definition: ([]const u8)?;
    pub frontend: []const u8;
    pub frontend_opt: []const ProtoKeyValue;
    /// 4 was removed in BuildKit v0.11.0.
    pub allow_result_return: bool;
    pub allow_result_array_ref: bool;
    /// apicaps.CapSolveInlineReturn deprecated
    pub final: bool;
    pub exporter_attr: []const u8;
    /// CacheImports was added in BuildKit v0.4.0.
    /// apicaps:CapImportCaches
    pub cache_imports: []const []const u8;
    /// apicaps:CapFrontendInputs
    pub frontend_inputs: []const ProtoKeyValue;
    pub evaluate: bool;
    pub source_policies: []const []const u8;

    pub static fn default(): FrontendSolveRequest {
        return FrontendSolveRequest{
            .definition = null,
            .frontend = "",
            .frontend_opt = &.{},
            .allow_result_return = false,
            .allow_result_array_ref = false,
            .final = false,
            .exporter_attr = "",
            .cache_imports = &.{},
            .frontend_inputs = &.{},
            .evaluate = false,
            .source_policies = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.SolveRequest";
    }

    pub static fn fieldCount(): usize {
        return 11;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 2, _.frontend);
        try w.writeBoolField(alloc, 5, _.allow_result_return);
        try w.writeBoolField(alloc, 6, _.allow_result_array_ref);
        try w.writeBoolField(alloc, 10, _.final);
        try w.writeStringField(alloc, 11, _.exporter_attr);
        try w.writeBoolField(alloc, 14, _.evaluate);
        return try w.toOwnedSlice(alloc);
    }
}

/// CacheOptionsEntry corresponds to the control.CacheOptionsEntry
pub struct FrontendCacheOptionsEntry {
    pub type_: []const u8;
    pub attrs: []const ProtoKeyValue;

    pub static fn default(): FrontendCacheOptionsEntry {
        return FrontendCacheOptionsEntry{
            .type_ = "",
            .attrs = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.CacheOptionsEntry";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.type_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendSolveResponse {
    /// deprecated
    /// 
    /// can be used by readfile request
    pub ref_: []const u8;
    /// these fields are returned when allowMapReturn was set
    pub result: ([]const u8)?;

    pub static fn default(): FrontendSolveResponse {
        return FrontendSolveResponse{
            .ref_ = "",
            .result = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.SolveResponse";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReadFileRequest {
    pub ref_: []const u8;
    pub file_path: []const u8;
    pub range: ([]const u8)?;
    pub mount_index: i32;

    pub static fn default(): FrontendReadFileRequest {
        return FrontendReadFileRequest{
            .ref_ = "",
            .file_path = "",
            .range = null,
            .mount_index = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReadFileRequest";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 2, _.file_path);
        try w.writeInt32Field(alloc, 4, _.mount_index);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendFileRange {
    pub offset: i64;
    pub length: i64;

    pub static fn default(): FrontendFileRange {
        return FrontendFileRange{
            .offset = 0,
            .length = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.FileRange";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeInt64Field(alloc, 1, _.offset);
        try w.writeInt64Field(alloc, 2, _.length);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReadFileResponse {
    pub data: []const u8;

    pub static fn default(): FrontendReadFileResponse {
        return FrontendReadFileResponse{
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReadFileResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.data);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReadDirRequest {
    pub ref_: []const u8;
    pub dir_path: []const u8;
    pub include_pattern: []const u8;
    pub mount_index: i32;

    pub static fn default(): FrontendReadDirRequest {
        return FrontendReadDirRequest{
            .ref_ = "",
            .dir_path = "",
            .include_pattern = "",
            .mount_index = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReadDirRequest";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 2, _.dir_path);
        try w.writeStringField(alloc, 3, _.include_pattern);
        try w.writeInt32Field(alloc, 4, _.mount_index);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReadDirResponse {
    pub entries: []const []const u8;

    pub static fn default(): FrontendReadDirResponse {
        return FrontendReadDirResponse{
            .entries = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReadDirResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendStatFileRequest {
    pub ref_: []const u8;
    pub path: []const u8;
    pub mount_index: i32;

    pub static fn default(): FrontendStatFileRequest {
        return FrontendStatFileRequest{
            .ref_ = "",
            .path = "",
            .mount_index = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.StatFileRequest";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        try w.writeStringField(alloc, 2, _.path);
        try w.writeInt32Field(alloc, 3, _.mount_index);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendStatFileResponse {
    pub stat: ([]const u8)?;

    pub static fn default(): FrontendStatFileResponse {
        return FrontendStatFileResponse{
            .stat = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.StatFileResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendEvaluateRequest {
    pub ref_: []const u8;

    pub static fn default(): FrontendEvaluateRequest {
        return FrontendEvaluateRequest{
            .ref_ = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.EvaluateRequest";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.ref_);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendEvaluateResponse {
    pub frontend_api_caps: []const []const u8;
    pub llb_caps: []const []const u8;
    pub workers: []const []const u8;

    pub static fn default(): FrontendEvaluateResponse {
        return FrontendEvaluateResponse{
            .frontend_api_caps = &.{},
            .llb_caps = &.{},
            .workers = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.EvaluateResponse";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendWarnRequest {
    pub digest: []const u8;
    pub level: i64;
    pub short: []const u8;
    pub detail: []const []const u8;
    pub url: []const u8;
    pub info: ([]const u8)?;
    pub ranges: []const []const u8;

    pub static fn default(): FrontendWarnRequest {
        return FrontendWarnRequest{
            .digest = "",
            .level = 0,
            .short = "",
            .detail = &.{},
            .url = "",
            .info = null,
            .ranges = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.WarnRequest";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.digest);
        try w.writeInt64Field(alloc, 2, _.level);
        try w.writeStringField(alloc, 3, _.short);
        try w.writeStringField(alloc, 5, _.url);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendWarnResponse {
    pub container_id: []const u8;
    /// For mount input values we can use random identifiers passed with ref
    pub mounts: []const []const u8;
    pub network: i32;
    pub platform: ([]const u8)?;
    pub constraints: ([]const u8)?;
    pub extra_hosts: []const []const u8;
    pub hostname: []const u8;

    pub static fn default(): FrontendWarnResponse {
        return FrontendWarnResponse{
            .container_id = "",
            .mounts = &.{},
            .network = 0,
            .platform = null,
            .constraints = null,
            .extra_hosts = &.{},
            .hostname = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.WarnResponse";
    }

    pub static fn fieldCount(): usize {
        return 7;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.container_id);
        try w.writeInt32Field(alloc, 3, _.network);
        try w.writeStringField(alloc, 7, _.hostname);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendNewContainerResponse {
    pub container_id: []const u8;

    pub static fn default(): FrontendNewContainerResponse {
        return FrontendNewContainerResponse{
            .container_id = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.NewContainerResponse";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.container_id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendReleaseContainerResponse {
    pub process_id: []const u8;
    pub input: ([]const u8)?;

    pub static fn default(): FrontendReleaseContainerResponse {
        return FrontendReleaseContainerResponse{
            .process_id = "",
            .input = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ReleaseContainerResponse";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.process_id);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendInitMessage {
    pub container_id: []const u8;
    pub meta: ([]const u8)?;
    pub fds: []const []const u8;
    pub tty: bool;
    pub security: i32;
    pub secretenv: []const []const u8;

    pub static fn default(): FrontendInitMessage {
        return FrontendInitMessage{
            .container_id = "",
            .meta = null,
            .fds = &.{},
            .tty = false,
            .security = 0,
            .secretenv = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.InitMessage";
    }

    pub static fn fieldCount(): usize {
        return 6;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.container_id);
        try w.writeBoolField(alloc, 4, _.tty);
        try w.writeInt32Field(alloc, 5, _.security);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendExitMessage {
    pub code: u32;
    pub error_: ([]const u8)?;

    pub static fn default(): FrontendExitMessage {
        return FrontendExitMessage{
            .code = 0,
            .error_ = null,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ExitMessage";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendStartedMessage {
    /// what fd the data was from
    pub fd: u32;
    /// true if eof was reached
    pub eof: bool;
    pub data: []const u8;

    pub static fn default(): FrontendStartedMessage {
        return FrontendStartedMessage{
            .fd = 0,
            .eof = false,
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.StartedMessage";
    }

    pub static fn fieldCount(): usize {
        return 3;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeBoolField(alloc, 2, _.eof);
        try w.writeStringField(alloc, 3, _.data);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendResizeMessage {
    pub rows: u32;
    pub cols: u32;

    pub static fn default(): FrontendResizeMessage {
        return FrontendResizeMessage{
            .rows = 0,
            .cols = 0,
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.ResizeMessage";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        * = _;
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendSignalMessage {
    /// we only send name (ie HUP, INT) because the int values
    /// are platform dependent.
    pub name: []const u8;

    pub static fn default(): FrontendSignalMessage {
        return FrontendSignalMessage{
            .name = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.SignalMessage";
    }

    pub static fn fieldCount(): usize {
        return 1;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.name);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendBlob {
    pub descriptor: ([]const u8)?;
    pub data: []const u8;

    pub static fn default(): FrontendBlob {
        return FrontendBlob{
            .descriptor = null,
            .data = "",
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Blob";
    }

    pub static fn fieldCount(): usize {
        return 2;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 2, _.data);
        return try w.toOwnedSlice(alloc);
    }
}

pub struct FrontendDescriptor {
    pub media_type: []const u8;
    pub digest: []const u8;
    pub size: i64;
    pub annotations: []const ProtoKeyValue;

    pub static fn default(): FrontendDescriptor {
        return FrontendDescriptor{
            .media_type = "",
            .digest = "",
            .size = 0,
            .annotations = &.{},
        };
    }

    pub static fn protoFullName(): []const u8 {
        return "moby.buildkit.v1.frontend.Descriptor";
    }

    pub static fn fieldCount(): usize {
        return 4;
    }

    pub fn encodeMinimalAlloc(alloc: std.mem.Allocator): ![]u8 {
        let w = ProtoWriter.init();
        defer w.deinit(alloc);
        try w.writeStringField(alloc, 1, _.media_type);
        try w.writeStringField(alloc, 2, _.digest);
        try w.writeInt64Field(alloc, 3, _.size);
        return try w.toOwnedSlice(alloc);
    }
}

pub const RPCS_MOBY_BUILDKIT_V1_FRONTEND: [17]GrpcMethodDescriptor = [
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ResolveImageConfig",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ResolveImageConfig",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ResolveSourceMeta",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ResolveSourceMeta",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Solve",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Solve",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ReadFile",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ReadFile",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ReadDir",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ReadDir",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "StatFile",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/StatFile",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Evaluate",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Evaluate",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Ping",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Ping",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Return",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Return",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Inputs",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Inputs",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "NewContainer",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/NewContainer",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ReleaseContainer",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ReleaseContainer",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ExecProcess",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ExecProcess",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ReadFileContainer",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ReadFileContainer",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "ReadDirContainer",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/ReadDirContainer",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "StatFileContainer",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/StatFileContainer",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
    GrpcMethodDescriptor{
        .service = "moby.buildkit.v1.frontend.LLBBridge",
        .method = "Warn",
        .path = "/moby.buildkit.v1.frontend.LLBBridge/Warn",
        .request_type = "bytes",
        .response_type = "bytes",
        .client_streaming = false,
        .server_streaming = false,
    },
];

