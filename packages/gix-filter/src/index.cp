// Source: crates.io/gix-filter@0.37.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 2831 -> CP LOC: 2296 (81.1%)
// Git filter pipelines: ident ($Id$), EOL/CRLF conversion with safecrlf, working-tree-encoding,
// and clean/smudge/long-running process v2 filter drivers.
// Pure CP port of crates.io/gix-filter@0.37.0.

export {
    HashKind,
    computeGitBlobHashHex,
    identUndo,
    identApply,
} from "./ident.cp";

export {
    EolMode,
    AutoCrlf,
    AttributesDigest,
    EolConfiguration,
    CrlfRoundTripCheck,
    EolStats,
    EolError,
    checkSafeCrlf,
    eolConvertToGit,
    eolConvertToWorktree,
} from "./eol.cp";

export {
    WorktreeEncoding,
    WorktreeEncodingError,
    encodeToGit,
    encodeToWorktree,
} from "./worktree.cp";

export {
    MAX_PKT_DATA_LEN,
    PacketKind,
    PacketFrame,
    writeFlushPkt,
    writeDataPkt,
    writeTextPkt,
    writeKeyValuePkt,
    PacketReader,
    trimTrailingNewline,
    ProcessStatus,
    Capabilities,
    HeaderPair,
    ProcessRequest,
    ProcessResponse,
    encodeClientHandshake,
    encodeServerHandshake,
    decodeHandshake,
    encodeProcessRequest,
    decodeProcessRequest,
    encodeProcessResponse,
    decodeProcessResponse,
    ProcessServer,
    ProcessClient,
} from "./driver_process.cp";

export {
    Operation,
    ApplyDelay,
    Driver,
    DelayedKey,
    DriverApplyOutcome,
    DriverHandlerFn,
    substituteFileArg,
    DelayedBlobEntry,
    RunningProcess,
    ShutdownReport,
    DriverState,
} from "./driver.cp";

export {
    PipelineContext,
    PipelineOptions,
    TriState,
    FilterAttributes,
    DoubleBuffers,
    ToGitOutcome,
    ToWorktreeOutcome,
    Pipeline,
} from "./pipeline.cp";
