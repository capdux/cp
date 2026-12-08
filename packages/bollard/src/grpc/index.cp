// BuildKit gRPC client, drivers, filesync, LLB, Dockerfile parser, and session providers
// mirroring `crates.io/bollard@0.22.0/src/grpc/mod.rs`.

// --- grpc/build ---
export {
    SecretSourceKind,
    SecretSource,
    NamedSecret,
    SshAgentSourceKind,
    SshAgentSource,
    NamedSshAgent,
    ImageBuildSessionProviders,
    ImageBuildHostIp,
    ImageBuildNetworkMode,
    ImageBuildPlatform,
    ImageBuildOutputCompression,
    NamedContextKind,
    NamedContext,
    CacheOptionsEntry,
    ImageBuildLoadInputKind,
    ImageBuildLoadInput,
    ImageBuildFrontendOptions,
    OwnedAttrPair,
    pushAttr,
    freeOwnedAttrs,
} from "./build";

// --- grpc/client ---
export {
    CONTROL_SERVICE_NAME,
    CONTROL_SOLVE_METHOD,
    CONTROL_STATUS_METHOD,
    CONTROL_SESSION_METHOD,
    CONTROL_LIST_WORKERS_METHOD,
    CONTROL_INFO_METHOD,
    CONTROL_DISK_USAGE_METHOD,
    CONTROL_PRUNE_METHOD,
    ChannelEndpointKind,
    BuildkitChannel,
    ControlSolveRequest,
    ControlSolveResponse,
    StatusVertex,
    StatusVertexProgress,
    StatusVertexLog,
    BuildkitStatusUpdate,
    BuildkitWorkerRecord,
    BuildkitDaemonInfo,
    BuildkitDiskUsageOptions,
    BuildkitUsageRecord,
    BuildkitPruneOptions,
    BuildkitControlClient,
} from "./client";

// --- grpc/dockerfile ---
export {
    DockerfileInstructionKind,
    DockerfileInstruction,
    DockerfileStage,
    ParsedDockerfile,
    parseDockerfile,
    resolveDockerignorePathAlloc,
} from "./dockerfile";

// --- grpc/driver_buildkitd ---
export {
    DEFAULT_BUILDKITD_UNIX_SOCKET,
    DEFAULT_BUILDKITD_TCP_ADDR,
    BuildkitdTlsConfig,
    BuildkitDaemonDriver,
    BuildkitDaemonResult,
} from "./driver_buildkitd";

// --- grpc/driver_docker_container ---
export {
    DEFAULT_BUILDKIT_IMAGE,
    DEFAULT_BUILDKIT_CONTAINER_PREFIX,
    DEFAULT_BUILDKIT_STATE_MOUNT,
    DEFAULT_BOOTSTRAP_TIMEOUT_SECS,
    DockerContainerLifecycle,
    DockerContainerRemoveOptions,
    DockerContainerBuilder,
    DockerContainerDriver,
} from "./driver_docker_container";

// --- grpc/driver_gateway ---
export {
    GATEWAY_SERVICE_NAME,
    GATEWAY_RESOLVE_IMAGE_CONFIG_METHOD,
    GATEWAY_SOLVE_METHOD,
    GATEWAY_READ_FILE_METHOD,
    GATEWAY_STAT_FILE_METHOD,
    GATEWAY_READ_DIR_METHOD,
    GATEWAY_PING_METHOD,
    GATEWAY_NEW_CONTAINER_METHOD,
    GATEWAY_RELEASE_CONTAINER_METHOD,
    GATEWAY_EXEC_PROCESS_METHOD,
    GatewayResolveMode,
    GatewayResolveImageConfigRequest,
    GatewayResolveImageConfigResponse,
    GatewayReadFileRequest,
    GatewayStatFileRequest,
    GatewayReadDirRequest,
    GatewayMountType,
    GatewayMount,
    GatewayNewContainerRequest,
    GatewayExecRequest,
    GatewaySolveRequest,
    GatewayResult,
    GatewayContext,
} from "./driver_gateway";

// --- grpc/driver_moby ---
export {
    MOBY_GRPC_ENDPOINT,
    MOBY_SESSION_ENDPOINT,
    MobyDriver,
} from "./driver_moby";

// --- grpc/driver_types ---
export {
    Entitlement,
    ImageExporterKind,
    DefinitionExporter,
    LocalMount,
    SolveCredential,
    SolveSecret,
    SolveSshAgent,
    DefinitionSolveOptions,
    LlbDefinition,
    DefinitionSolveRequest,
    DefinitionSolveResult,
    DriverKind,
} from "./driver_types";

// --- grpc/error ---
export {
    GrpcErrorKind,
    GrpcError,
    GrpcAuthErrorKind,
    GrpcAuthError,
    GrpcSshErrorKind,
    GrpcSshError,
} from "./error";

// --- grpc/export ---
export {
    ImageExporterOCIOutputCompression,
    ImageExporterFormat,
    ImageExporterOutput,
    ImageExporterRequest,
} from "./export";

// --- grpc/filesync_server ---
export {
    FILESYNC_SERVICE_NAME,
    FILESYNC_DIFFCOPY_METHOD,
    FILESYNC_TARSTREAM_METHOD,
    FILESEND_SERVICE_NAME,
    FILESEND_DIFFCOPY_METHOD,
    META_DIR_NAME,
    META_INCLUDE_PATTERNS,
    META_EXCLUDE_PATTERNS,
    META_FOLLOW_PATHS,
    META_OVERRIDE_EXCLUDES,
    FILESYNC_DATA_CHUNK_SIZE,
    DiffCopyPacketType,
    DiffCopyPacket,
    FileSyncDirSource,
    DiffCopyRequestMeta,
    DiffCopySession,
    FileSyncServer,
    DiffCopyOpenResult,
    freePacketList,
} from "./filesync_server";

// --- grpc/filesync_walk ---
export {
    FsStat,
    XattrPair,
    WalkEntry,
    WalkLimits,
    WalkCounters,
    WalkOptions,
    WalkResult,
    walkDirectory,
    filterTransferableXattrsAlloc,
} from "./filesync_walk";

// --- grpc/fsutil ---
export {
    isTransferableXattr,
    FileMode,
} from "./fsutil";

// --- grpc/io ---
export {
    DEFAULT_READER_CHUNK_SIZE,
    MAX_GRPC_FRAME_CHUNK_SIZE,
    StreamChunk,
    ReaderStream,
    IntoAsyncRead,
    TarExportSink,
    GrpcFrameHeader,
    encodeGrpcFrameAlloc,
    isSafeRelativeExportPath,
} from "./io";

// --- grpc/llb ---
export {
    LlbMountType,
    LlbCacheSharing,
    LlbMount,
    LlbCopyAction,
    LlbMkdirAction,
    LlbMkfileAction,
    LlbRmAction,
    LlbVertexNode,
    LlbGraph,
} from "./llb";

// --- grpc/patternmatcher ---
export {
    CompiledPattern,
    PatternMatcherResult,
    PatternMatcher,
    matchComponent,
    cleanPatternAlloc,
    validatePatternSyntax,
    matchPathPattern,
} from "./patternmatcher";

// --- grpc/proto ---
export {
    WIRE_VARINT,
    WIRE_FIXED64,
    WIRE_LEN,
    WIRE_FIXED32,
    ProtoWriter,
    ProtoTag,
    ProtoReader,
    encodeDiffCopyPacketAlloc,
    decodeDiffCopyPacketAlloc,
    LlbSourceOp,
    LlbExecOp,
    computeLlbOpDigestAlloc,
    encodeLlbDefinitionAlloc,
} from "./proto";

// --- grpc/registry ---
export {
    ImageRegistryOutput,
} from "./registry";

// --- grpc/session ---
export {
    AUTH_SERVICE_NAME,
    AUTH_CREDENTIALS_METHOD,
    AUTH_FETCH_TOKEN_METHOD,
    AUTH_GET_TOKEN_AUTHORITY_METHOD,
    AUTH_VERIFY_TOKEN_AUTHORITY_METHOD,
    SECRETS_SERVICE_NAME,
    SECRETS_GET_SECRET_METHOD,
    HEADER_SESSION_UUID,
    HEADER_SESSION_NAME,
    HEADER_SESSION_SHAREDKEY,
    HEADER_SESSION_GRPC_METHOD,
    BuildRef,
    RegistryAuthEntry,
    CredentialsResponse,
    AuthProvider,
    SecretEntry,
    SecretResolveResult,
    SecretsProvider,
    BuildkitSession,
    computeSharedKeyHexAlloc,
} from "./session";

// --- grpc/ssh ---
export {
    DEFAULT_SSH_ID,
    SSH_FORWARD_SERVICE_NAME,
    SSH_FORWARD_CHECK_METHOD,
    SSH_FORWARD_FORWARD_METHOD,
    SshAgentBinding,
    CheckAgentRequest,
    CheckAgentResponse,
    ForwardAgentFrame,
    SshForwardServer,
    getSshAuthSockAlloc,
} from "./ssh";

// --- grpc/status_printer ---
export {
    TrackedVertexPhase,
    TrackedVertex,
    BuildProgressSummary,
    BuildProgressTracker,
} from "./status_printer";
