// Source: crates.io/gix-object@0.67.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 5924 -> CP LOC: 4824 (81.4%)
//
// Immutable and mutable Git objects (`Blob`, `Tree`, `Commit`, `Tag`), zero-copy streaming
// iterators (`TreeRefIter`, `CommitRefIter`, `TagRefIter`), commit message & trailer parsing,
// hierarchical `TreeEditor`, signature extraction/armor verification, and `MemoryObjectStore`.

export { ObjList } from "./list.cp";

export {
    ObjectKind,
    ObjectErrorKind,
    ObjectError,
    LooseHeaderBuf,
    DecodedLooseHeader,
    encodeLooseHeader,
    decodeLooseHeader,
    computeObjectId,
    appendBytes,
    writeNl,
    writeHeaderField,
    writeHeaderFieldMultiLine,
    writeTrustedHeaderId,
} from "./kind.cp";

export {
    ParsedHexHash,
    ParsedHeaderField,
    ParsedOid,
    isHexDigit,
    isValidHexHash,
    parseObjectIdHex,
    LineSplit,
    splitLine,
    parseHeaderField,
    parseAnyHeaderField,
    parseAnyHeaderFieldMultiLine,
    unfoldHeaderValue,
    ParsedSignature,
    parseSignatureValue,
    parseHexHashHeader,
} from "./parse.cp";

export {
    BlobRef,
    Blob,
    ObjectData,
} from "./blob.cp";

export {
    EntryKind,
    EntryMode,
    TreeEntryRef,
    TreeEntry,
    compareTreeEntryNames,
    TreeIterItem,
    TreeRefIter,
    TreeRef,
    DecodeTreeResult,
    decodeTreeRef,
    Tree,
} from "./tree.cp";

export {
    EditorEntry,
    TreeWriteCallback,
    validateTreePath,
    TreeWriteResult,
    TreeEditor,
} from "./tree_editor.cp";

export {
    TrailerRef,
    parseTrailerLine,
    TrailerIter,
    findTrailerBlockStart,
    BodyRef,
    CommitMessageRef,
} from "./commit_message.cp";

export {
    ExtraHeaderRef,
    ExtraHeader,
    CommitTokenKind,
    CommitToken,
    CommitIterState,
    CommitRefIter,
    CommitRef,
    DecodeCommitResult,
    decodeCommitRef,
    Commit,
    writeSignatureHeader,
} from "./commit.cp";

export {
    PGP_SIG_BEGIN,
    SSH_SIG_BEGIN,
    X509_SIG_BEGIN,
    TagMessageSplit,
    splitTagSignature,
    TagTokenKind,
    TagToken,
    TagIterState,
    TagRefIter,
    TagRef,
    DecodeTagResult,
    decodeTagRef,
    Tag,
} from "./tag.cp";

export {
    ObjectRef,
    DecodeObjectResult,
    decodeObject,
} from "./object.cp";

export {
    PGP_SIG_END,
    SSH_SIG_END,
    X509_SIG_END,
    SignatureFormat,
    SignatureTrust,
    SignatureStatus,
    detectSignatureFormat,
    validateSignatureArmor,
    ExtractedSignature,
    extractCommitSignature,
    extractTagSignature,
    attachCommitSignature,
    attachTagSignature,
    SignatureVerification,
} from "./signature.cp";

export {
    ObjectHeader,
    StoredObject,
    FindObjectResult,
    LookupPathResult,
    PeelResult,
    MemoryObjectStore,
} from "./find.cp";

export {
    OwnedObject,
    decodeOwnedObject,
} from "./object_convert.cp";

export {
    GPG_STATUS_PREFIX,
    GpgStatusKind,
    GpgStatusLine,
    classifyGpgKeyword,
    GpgVerifySummary,
    parseGpgStatusOutput,
    AllowedSignerEntry,
    SigningConfig,
} from "./signature_verify.cp";

export {
    HEADER_GPGSIG,
    HEADER_GPGSIG_SHA256,
    HEADER_MERGETAG,
    HEADER_CHANGE_ID,
    ExtraHeadersView,
    CommitFastSummary,
    extractCommitParents,
    extractCommitMessage,
} from "./commit_extra.cp";

export {
    TreeChangeKind,
    TreeChange,
    diffTreeRefs,
    WalkedEntry,
    walkTreeRecursive,
    freeWalkedEntries,
    countTreeBlobs,
} from "./tree_diff.cp";

export {
    CommitWalkItem,
    CommitAncestryWalker,
} from "./commit_graph.cp";

export {
    ValidationSeverity,
    ValidationReport,
    validateTreeBytes,
    validateCommitBytes,
    validateTagBytes,
    validateLooseObject,
} from "./validate.cp";

export {
    CommitBuilder,
    TagBuilder,
    TreeBuilder,
} from "./commit_builder.cp";
