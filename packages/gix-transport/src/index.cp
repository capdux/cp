// Source: crates.io/gix-transport@0.63.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 5104 -> CP LOC: 4649 (91.1%)
//
// Git transport layer abstracting over protocol V0/V1/V2 across git daemon, local file, SSH,
// and smart HTTP/HTTPS transports.
//
// Ported from `crates.io/gix-transport@0.63.0`:
// - `types.cp`:         `Protocol`, `Service`, `WriteMode`, `MessageKind`, `ExtraParam`, `ErrorClass`, `IoErrorKind`, `AuthenticationRequired`, `TransportError`
// - `capabilities.cp`:  `Capability`, `CapabilityValueIter`, `CapabilityIter`, `Capabilities`, `DetectedHandshake`, `detectHandshakeFromIter`
// - `bufread_ext.cp`:   `HandleProgress`, `ExtendedPacketReader`, `SetServiceResponse`, `RequestWriter`, `TransportUnitResult`
// - `traits.cp`:        `CommandCapability`, `invokeV2WithWriter`, `TransportInfo`, `AsyncTransportPhase`, `AsyncTransportState`, `DynTransportWithoutIO`
// - `git.cp`:           `ConnectMode`, `VirtualHost`, `parseVirtualHost`, `gitMessageConnect`, `ConnectionState`, `GitConnection`
// - `ssh.cp`:           `ProgramKind`, `SshError`, `SshInvocationError`, `PreparedCommand`, `SshConnectOptions`, `ConnectOptions`, `buildClientFeatureCheckCommand`
// - `file.cp`:          `ENV_VARS_TO_REMOVE`, `singleQuoteForShell`, `SpawnProcessOnDemand`, `sshConnect`, `fileConnect`, `resolveConnectPlan`
// - `http_redirect.cp`: `RedirectAction`, `schemeIsSafe`, `canReuseCredentials`, `reconcileBaseUrl`, `swapTails`, `appendUrl`, `parseWwwAuthenticateHeaders`, `findHeaderValue`
// - `http.cp`:          `FollowRedirects`, `ProxyAuthMethod`, `SslVersion`, `HttpVersion`, `SslVersionRangeInclusive`, `HttpOptions`, `CurlOptions`, `CurlErrorKind`, `PostBodyDataKind`, `HttpHeaderList`, `HttpTransport`, `httpConnect`

export {
    Protocol,
    Service,
    WriteMode,
    MessageKindTag,
    MessageKind,
    ExtraParam,
    ErrorClass,
    IoErrorKind,
    AuthenticationRequired,
    TransportErrorKind,
    TransportError,
} from "./types.cp";

export {
    CapabilityValueIter,
    Capability,
    CapabilityIter,
    CapabilitiesFromBytesResult,
    CapabilitiesParseResult,
    ExtractProtocolResult,
    Capabilities,
    DetectedHandshake,
    detectHandshakeFromIter,
} from "./capabilities.cp";

export {
    V1_STOP_DELIMITERS,
    V2_STOP_DELIMITERS,
    HandleProgress,
    PeekDataLineResult,
    ReadlineOutcome,
    ExtendedPacketReader,
    SetServiceResponse,
    RequestWriter,
    TransportUnitResult,
} from "./bufread_ext.cp";

export {
    CommandCapability,
    invokeV2WithWriter,
    isProtocolVersionSupported,
    TransportInfo,
    AsyncTransportPhase,
    AsyncTransportState,
    TransportWithoutIOVTable,
    DynTransportWithoutIO,
    defaultSetCredentialsUnsupported,
} from "./traits.cp";

export {
    DEFAULT_GIT_DAEMON_PORT,
    ConnectMode,
    VirtualHost,
    ParseHostResult,
    parseVirtualHost,
    ConnectMessageResult,
    gitMessageConnect,
    ConnectionState,
    GitConnection,
} from "./git.cp";

export {
    SshErrorKind,
    SshError,
    SshInvocationErrorKind,
    SshInvocationError,
    EnvPair,
    StdioMode,
    PreparedCommand,
    PrepareInvocationResult,
    StderrLineClassification,
    ProgramKind,
    SshConnectOptions,
    FeatureCheckResult,
    buildClientFeatureCheckCommand,
    determineClientKindStatic,
    ConnectOptions,
} from "./ssh.cp";

export {
    ENV_VARS_TO_REMOVE,
    singleQuoteForShell,
    PrepareSpawnCommandResult,
    SpawnProcessOnDemand,
    SshConnectResult,
    sshConnect,
    fileConnect,
    ResolvedTransportKind,
    ConnectPlanResult,
    resolveConnectPlan,
} from "./file.cp";

export {
    RedirectAction,
    schemeIsSafe,
    canReuseCredentials,
    BaseUrlResult,
    reconcileBaseUrl,
    swapTails,
    appendUrl,
    parseWwwAuthenticateHeaders,
    findHeaderValue,
} from "./http_redirect.cp";

export {
    DEFAULT_USER_AGENT_HEADER,
    FollowRedirects,
    ProxyAuthMethod,
    SslVersion,
    HttpVersion,
    SslVersionPair,
    SslVersionRangeInclusive,
    CurlOptions,
    CurlErrorKind,
    curlIsRetryable,
    HttpOptions,
    PostBodyDataKind,
    HttpHeaderList,
    isValidAuthScheme,
    isValidAuthCredential,
    AuthHeaderResult,
    buildAuthorizationHeader,
    checkContentType,
    HttpHandshakeResult,
    HttpRawResponse,
    HttpTransport,
    httpConnect,
} from "./http.cp";
