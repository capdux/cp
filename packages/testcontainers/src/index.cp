// Source: crates.io/testcontainers@0.29.2 (https://github.com/testcontainers/testcontainers-rs, MIT OR Apache-2.0) | Upstream LOC: 13946 -> CP LOC: 11189 (80.2%)
// Docker container lifecycle, wait strategies, mounts, networks, tar copy, buildables, compose, and watchdog in pure CP.

export {
    TcErr, ContainerMissingInfo, ClientErrorKind, ClientError,
    WaitContainerErrorKind, WaitContainerError, ExecErrorKind, ExecError,
    HttpWaitErrorKind, HttpWaitError, ComposeErrorKind, ComposeError,
    CopyErrorKind, TestcontainersErrorKind, TestcontainersError,
} from "./error.cp";

export {
    PortProtocol, ContainerPort, PortMapping, HostIpFamily,
    HostPortBinding, PortBindingEntry, Ports,
} from "./ports.cp";

export {
    MountType, AccessMode, BindPropagation, MountTmpfsOptions, Mount,
} from "./mounts.cp";

export {
    NetworkAttachment, NetworkCreateOptions, ManagedNetwork,
} from "./network.cp";

export { HealthStatus, Healthcheck } from "./healthcheck.cp";

export {
    LogSource, LogFrame, ConsumerLogLevel, LoggingConsumer, LogStream,
} from "./logs.cp";

export {
    LogWaitStrategy, HealthWaitStrategy, ExitWaitStrategy,
    HttpHeaderKV, HttpProbeResponse, HttpWaitStrategy,
    WaitForKind, WaitFor, CmdWaitForKind, CmdWaitFor,
} from "./wait.cp";

export {
    DEFAULT_DOCKER_HOST, DEFAULT_STARTUP_TIMEOUT_MS, ContainerDropCommand,
    DockerEndpointScheme, DockerEndpoint, PropertyEntry, TcConfig,
} from "./env_config.cp";

export {
    TAR_BLOCK_SIZE, CopyDataSourceKind, CopyDataSource, CopyTargetOptions,
    CopyToContainer, CopyToContainerCollection, TarEntry, TarArchiveBuilder,
} from "./copy.cp";

export {
    ImageSelectionKind, ImageSelection, ImageReference, StringKV,
    ExecCommand, ReuseDirective, CgroupnsMode, HostTargetKind, ExtraHost,
    Ulimit, ContainerState, ContainerRequest,
} from "./image.cp";

export {
    BuildImageOptions, BuildContextFile, BuildContextBuilder,
    GenericBuildableImage, buildSocatRequest, buildDockerCliRequest,
} from "./buildable.cp";

export {
    TC_LABEL_MANAGED, TC_LABEL_SESSION_ID, TC_LABEL_REUSE_HASH,
    ContainerStatus, ExecResult, ContainerRecord, DockerClient,
} from "./client.cp";

export {
    RawContainer, Container, ContainerAsync, ContainerRunner, Watchdog,
} from "./container.cp";

export {
    ComposeMode, LocalComposeOptions, ComposeServiceEntry, ComposeStack,
} from "./compose.cp";

export {
    DOCKER_API_VERSION, RestartPolicyName, RestartPolicy, DeviceMapping,
    DockerLogConfig, ResourceLimits, DockerHostConfig, ExecCreateConfig,
    DockerApiPaths,
} from "./docker_api.cp";

export {
    ResolvedHostKind, ResolvedHost, ContainerRuntimeKind, SocketCandidate, HostResolver,
} from "./host_resolver.cp";

export {
    ReuseFingerprint, ReuseLookupResult, ReuseEvaluator,
} from "./reuse.cp";

export {
    RYUK_IMAGE_NAME, RYUK_IMAGE_TAG, RYUK_PORT,
    RyukFilter, RyukProtocolCodec, CleanupReport, RyukSession,
} from "./ryuk.cp";

export {
    ParsedHttpResponse, HttpProbeCodec, WaitBudget,
} from "./http_wait.cp";

export {
    TarEntryKind, ExtendedTarMember, sanitizeContainerPath,
    verifyTarHeaderChecksum, ExtendedTarArchive,
} from "./tar_fs.cp";

export {
    ContainerisedComposeOptions, AutoComposeOptions, ComposeServiceSpec, ComposeFileModel,
} from "./compose_ext.cp";

export {
    PullPolicy, PipelinePhase, PipelineTrace, PipelineRunner,
} from "./runner_pipeline.cp";

export {
    SystemVersion, SystemInfo, ImageSummary, ImageInspect, VolumeInfo,
    IpamPoolConfig, NetworkInspect, StreamProgressEvent,
    ContainerStatsSnapshot, DockerEventType, DockerEventMessage,
} from "./bollard_models.cp";

export {
    DEFAULT_REGISTRY, DEFAULT_NAMESPACE, DEFAULT_TAG,
    ParsedOciImage, RegistryCredential, RegistryAuthStore,
} from "./registry_auth.cp";

export {
    HealthLogEntry, ContainerHealthState, EndpointNetworkInfo, ContainerInspectSnapshot,
} from "./container_inspect.cp";

export {
    wildcardMatch, matchAnyLogLine, PatternLogWaitStrategy,
    CompositeWaitMode, WaitEvaluationContext, WaitEvaluationReport, CompositeWaitStrategy,
} from "./wait_strategies_ext.cp";

export {
    stripAnsiCodes, SyncLogReader, RingLogBuffer,
    DropActionKind, DeferredDropTask, AsyncDropQueue,
} from "./sync_reader.cp";

export { DockerCliCommand, DockerCliBuilder } from "./docker_cli_builder.cp";

export {
    appendJsonString, unescapeJsonString, JsonTokenKind, JsonToken,
    JsonScanner, jsonExtractString, jsonExtractI64, jsonExtractBool,
    ContainerCreateResponse, JsonObjectBuilder,
} from "./json_codec.cp";

export { ExecState, ExecInspectResult, ExecSession } from "./exec_session.cp";

export { Ipv4Cidr, DnsAliasEntry, NetworkDnsTable } from "./network_manager.cp";

export {
    EphemeralPortAllocator, ContainerFilter, listMatchingContainers,
} from "./container_pool.cp";

export {
    DockerfileInstructionKind, DockerfileInstruction, BuildStage, ParsedDockerfile,
} from "./dockerfile_parser.cp";

export { expandComposeTemplate, ComposeOrchestrator } from "./compose_runner.cp";

export { DockerTlsMode, DockerTlsConfig } from "./tls_config.cp";

export { DiagnosticLevel, DiagnosticEntry, DiagnosticRecorder } from "./diagnostics.cp";

export {
    ConfigSourceTier, ProvenanceEntry, EnvMap, DockerContextMeta, LayeredConfigResolver,
} from "./env_sources.cp";

export {
    DockerHttpMethod, DockerHttpRequest, classifyDockerHttpStatus, decodeDockerHttpResponse,
} from "./docker_http_client.cp";

export { CachedImage, PullDecision, LocalImageStore } from "./image_cache.cp";

export { LifecycleTransition, LifecycleStateMachine } from "./container_lifecycle.cp";

export { ManagedVolume, VolumeRegistry } from "./volume_manager.cp";

export {
    HOST_TESTCONTAINERS_INTERNAL, PortForwardRule, HostPortExposer,
} from "./port_forwarder.cp";

export {
    MIN_SUPPORTED_API_MAJOR, MIN_SUPPORTED_API_MINOR, DEFAULT_API_MAJOR,
    DEFAULT_API_MINOR, DockerApiVersion, negotiateApiVersion,
    DockerConnectionInfo, ClientFactory,
} from "./bollard_client.cp";

export { ImageRequestBuilder } from "./image_ext.cp";

export { ShellExecHelper, ExecBatchReport, ExecBatchRunner } from "./exec_runner.cp";

export { ComposePsEntry, parseComposePsNdjson, ComposeClient } from "./compose_client.cp";

export { StopStrategy, SessionSummary, TestSession } from "./container_registry.cp";

export {
    HelloWorldImage, AlpineImage, BusyboxImage, NginxImage, HttpBinImage,
} from "./container_builder_presets.cp";

export { parseDotEnv, formatDotEnv } from "./env_file_parser.cp";

export { DockerIgnoreRule, DockerIgnoreMatcher } from "./dockerignore.cp";

export { DEFAULT_DOCKER_CAPS, CapabilitySet } from "./seccomp_caps.cp";

export { DockerEventFilter, EventBusStats, DockerEventBus } from "./docker_events.cp";

export {
    KIB, MIB, GIB, MIN_DOCKER_MEMORY_BYTES, parseMemoryBytes,
    parseDurationMs, formatByteSize, validateResourceLimits, buildResourceLimitsFromStrings,
} from "./resource_quota.cp";

export {
    MEDIA_TYPE_OCI_MANIFEST, MEDIA_TYPE_OCI_INDEX, MEDIA_TYPE_DOCKER_MANIFEST,
    OciPlatform, OciDescriptor, OciManifest, OciImageIndex,
} from "./registry_manifest.cp";

export { FsChangeKind, FsChangeEntry, ContainerRequestDiff } from "./container_diff.cp";

export { ServiceWaitSpec, ComposeReadinessReport, ComposeReadinessChecker } from "./compose_wait.cp";

export { DaemonCapabilities } from "./docker_socket_probe.cp";

export {
    LABEL_TC, LABEL_TC_LANG, LABEL_TC_VERSION, LABEL_TC_SESSION_ID,
    LABEL_TC_REUSE, LABEL_TC_REUSE_HASH, LabelSet,
} from "./container_labels.cp";

export {
    parsePortMappingSpec, parseExposedPortList, isValidContainerName,
    isValidDockerResourceName, generateScopedName,
} from "./spec_parsers.cp";

export { ConnectionUriBuilder } from "./connection_string.cp";

export { PsTableRow, ContainerPsTable } from "./container_snapshot.cp";

export {
    RetryConfig, startWithRetry, validateContainerRequest, summarizeContainerRequest,
} from "./retry_runner.cp";

export { TopologyNode, ContainerTopology } from "./topology.cp";

export { HealthPollVerdict, HealthcheckPoller, simulateHealthSequence } from "./health_poller.cp";
