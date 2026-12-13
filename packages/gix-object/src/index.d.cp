// Type definitions for CP

export class ObjList {
    ptr: []T,
    len: usize,
    cap: usize,
    fn new(): ObjList<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]T;
    fn asMutSlice(_: auto): []T;
    fn push(_: auto, item: T);
    fn pushSlice(_: auto, items: &[]T);
    fn pop(_: auto): T?;
}

export enum ObjectKind {
    Tree,
    Blob,
    Commit,
    Tag
}

export enum ObjectErrorKind {
    None,
    InvalidKind,
    InvalidHeader,
    InvalidHash,
    InvalidSignature,
    InvalidMode,
    InvalidPath,
    MissingField,
    UnexpectedEof,
    NewlineInHeader,
    NotFound,
    KindMismatch,
    OutOfMemory
}

export class ObjectError {
    kind: ObjectErrorKind,
    detail: &[]u8,
    fn ok(): ObjectError;
    fn fail(kind: ObjectErrorKind, detail: &[]u8): ObjectError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class LooseHeaderBuf {
    buf: [32]u8,
    len: usize,
    fn empty(): LooseHeaderBuf;
    fn asSlice(): &[]u8;
}

export class DecodedLooseHeader {
    ok: bool,
    kind: ObjectKind,
    size: u64,
    header_len: usize,
    err: ObjectError,
    fn success(kind: ObjectKind, size: u64, header_len: usize): DecodedLooseHeader;
    fn failure(err: ObjectError): DecodedLooseHeader;
}

export fn encodeLooseHeader(kind: ObjectKind, size: u64): LooseHeaderBuf;
export fn decodeLooseHeader(input: &[]u8): DecodedLooseHeader;
export fn computeObjectId(hash_kind: HashKind, kind: ObjectKind, payload: &[]u8): ObjectId;
export fn appendBytes(out: &mut ObjList<u8>, bytes: &[]u8);
export fn writeNl(out: &mut ObjList<u8>);
export fn writeHeaderField(out: &mut ObjList<u8>, name: &[]u8, value: &[]u8): ObjectError;
export fn writeHeaderFieldMultiLine(out: &mut ObjList<u8>, name: &[]u8, value: &[]u8): ObjectError;
export fn writeTrustedHeaderId(out: &mut ObjList<u8>, name: &[]u8, oid: ObjectId);
export class ParsedHexHash {
    ok: bool,
    hex: &[]u8,
    rest: &[]u8,
    err: ObjectError,
    fn success(hex: &[]u8, rest: &[]u8): ParsedHexHash;
    fn failure(err: ObjectError): ParsedHexHash;
}

export class ParsedHeaderField {
    ok: bool,
    name: &[]u8,
    value: &[]u8,
    rest: &[]u8,
    err: ObjectError,
    fn success(name: &[]u8, value: &[]u8, rest: &[]u8): ParsedHeaderField;
    fn failure(err: ObjectError): ParsedHeaderField;
}

export class ParsedOid {
    ok: bool,
    oid: ObjectId,
    err: ObjectError,
    fn success(oid: ObjectId): ParsedOid;
    fn failure(err: ObjectError): ParsedOid;
}

export fn isHexDigit(b: u8): bool;
export fn isValidHexHash(s: &[]u8): bool;
export fn parseObjectIdHex(hex: &[]u8): ParsedOid;
export class LineSplit {
    line: &[]u8,
    rest: &[]u8,
    found_nl: bool,
}

export fn splitLine(input: &[]u8): LineSplit;
export fn parseHeaderField(input: &[]u8, expected_name: &[]u8): ParsedHeaderField;
export fn parseAnyHeaderField(input: &[]u8): ParsedHeaderField;
export fn parseAnyHeaderFieldMultiLine(input: &[]u8): ParsedHeaderField;
export fn unfoldHeaderValue(raw_value: &[]u8, out: &mut ObjList<u8>);
export class ParsedSignature {
    ok: bool,
    sig: SignatureRef,
    err: ObjectError,
    fn success(sig: SignatureRef): ParsedSignature;
    fn failure(err: ObjectError): ParsedSignature;
}

export fn parseSignatureValue(value: &[]u8): ParsedSignature;
export fn parseHexHashHeader(input: &[]u8, expected_name: &[]u8): ParsedHexHash;
export class BlobRef {
    data: &[]u8,
    fn fromBytes(data: &[]u8): BlobRef;
    fn kind(): ObjectKind;
    fn size(): u64;
    fn looseHeader(): LooseHeaderBuf;
    fn writeTo(out: &mut ObjList<u8>);
    fn objectId(hash_kind: HashKind): ObjectId;
    fn toOwned(): Blob;
    fn eql(other: BlobRef): bool;
}

export class Blob {
    data: ObjList<u8>,
    fn new(): Blob;
    fn fromSlice(bytes: &[]u8): Blob;
    fn deinit(_: auto);
    fn kind(): ObjectKind;
    fn size(): u64;
    fn looseHeader(): LooseHeaderBuf;
    fn asRef(): BlobRef;
    fn writeTo(out: &mut ObjList<u8>);
    fn objectId(hash_kind: HashKind): ObjectId;
    fn eql(other: Blob): bool;
}

export class ObjectData {
    kind: ObjectKind,
    hash_kind: HashKind,
    data: &[]u8,
    fn new(kind: ObjectKind, hash_kind: HashKind, data: &[]u8): ObjectData;
    fn size(): u64;
    fn looseHeader(): LooseHeaderBuf;
    fn objectId(): ObjectId;
    fn tryIntoBlob(): BlobRef?;
}

export enum EntryKind {
    Tree,
    Blob,
    BlobExecutable,
    Link,
    Commit
}

export class EntryMode {
    raw: u16,
    fn tree(): EntryMode;
    fn blob(): EntryMode;
    fn blobExecutable(): EntryMode;
    fn link(): EntryMode;
    fn commit(): EntryMode;
    fn fromRaw(val: u16): EntryMode;
    fn fromBytes(bytes: &[]u8): EntryMode?;
    fn kind(): EntryKind;
    fn asBytes(): &[]u8;
    fn isTree(): bool;
    fn isBlob(): bool;
    fn isBlobOrSymLink(): bool;
    fn isCommit(): bool;
    fn eql(other: EntryMode): bool;
}

export class TreeEntryRef {
    mode: EntryMode,
    filename: &[]u8,
    oid: ObjectId,
    fn new(mode: EntryMode, filename: &[]u8, oid: ObjectId): TreeEntryRef;
    fn eql(other: TreeEntryRef): bool;
    fn toOwned(allocator: std.mem.Allocator): !TreeEntry;
}

export class TreeEntry {
    mode: EntryMode,
    filename: &[]u8,
    oid: ObjectId,
    fn new(allocator: std.mem.Allocator, mode: EntryMode, filename: &[]u8, oid: ObjectId): !TreeEntry;
    fn freeOwned(_: auto, allocator: std.mem.Allocator);
    fn asRef(): TreeEntryRef;
    fn eql(other: TreeEntry): bool;
}

export fn compareTreeEntryNames(a_name: &[]u8, a_is_tree: bool, b_name: &[]u8, b_is_tree: bool): i8;
export class TreeIterItem {
    ok: bool,
    entry: TreeEntryRef,
    err: ObjectError,
    fn success(entry: TreeEntryRef): TreeIterItem;
    fn failure(err: ObjectError): TreeIterItem;
}

export class TreeRefIter {
    data: &[]u8,
    hash_kind: HashKind,
    fn fromBytes(data: &[]u8, hash_kind: HashKind): TreeRefIter;
    fn isEmpty(): bool;
    fn next(_: auto): TreeIterItem?;
    fn findEntry(_: auto, filename: &[]u8): TreeEntryRef?;
}

export class TreeRef {
    entries: ObjList<TreeEntryRef>,
    fn empty(): TreeRef;
    fn deinit(_: auto);
    fn len(): usize;
    fn findEntry(filename: &[]u8): TreeEntryRef?;
    fn writeTo(out: &mut ObjList<u8>);
    fn toOwned(allocator: std.mem.Allocator): !Tree;
}

export class DecodeTreeResult {
    ok: bool,
    tree: TreeRef,
    err: ObjectError,
    fn success(t: TreeRef): DecodeTreeResult;
    fn failure(err: ObjectError): DecodeTreeResult;
}

export fn decodeTreeRef(data: &[]u8, hash_kind: HashKind): DecodeTreeResult;
export class Tree {
    allocator: std.mem.Allocator,
    entries: ObjList<TreeEntry>,
    fn empty(allocator: std.mem.Allocator): Tree;
    fn deinit(_: auto);
    fn kind(): ObjectKind;
    fn len(): usize;
    fn addEntry(_: auto, mode: EntryMode, filename: &[]u8, oid: ObjectId): !void;
    fn sortEntries(_: auto);
    fn findEntry(filename: &[]u8): TreeEntry?;
    fn writeTo(out: &mut ObjList<u8>);
    fn objectId(hash_kind: HashKind): ObjectId;
}

export class EditorEntry {
    path: &[]u8,
    mode: EntryMode,
    oid: ObjectId,
    active: bool,
}

export fn validateTreePath(path: &[]u8): ObjectError;
export class TreeWriteResult {
    ok: bool,
    oid: ObjectId,
    trees_written: usize,
    err: ObjectError,
    fn success(oid: ObjectId, count: usize): TreeWriteResult;
    fn failure(err: ObjectError): TreeWriteResult;
}

export class TreeEditor {
    allocator: std.mem.Allocator,
    hash_kind: HashKind,
    entries: ObjList<EditorEntry>,
    fn new(allocator: std.mem.Allocator, hash_kind: HashKind): TreeEditor;
    fn fromTree(allocator: std.mem.Allocator, hash_kind: HashKind, tree: &Tree): !TreeEditor;
    fn deinit(_: auto);
    fn activeCount(): usize;
    fn upsert(_: auto, path: &[]u8, kind: EntryKind, oid: ObjectId): !ObjectError;
    fn remove(_: auto, path: &[]u8): bool;
    fn get(path: &[]u8): EditorEntry?;
    fn writeRootTree(_: auto, on_tree: TreeWriteCallback?, ctx: (&mut anyopaque)?): !TreeWriteResult;
    fn buildSubtree(_: auto, dir_prefix: &[]u8, on_tree: TreeWriteCallback?, ctx: (&mut anyopaque)?, count: &mut usize): !ObjectId;
}

export class TrailerRef {
    token: &[]u8,
    value: &[]u8,
    fn new(token: &[]u8, value: &[]u8): TrailerRef;
    fn eql(other: TrailerRef): bool;
    fn tokenMatchesIgnoreCase(expected: &[]u8): bool;
}

export fn parseTrailerLine(line: &[]u8): TrailerRef?;
export class TrailerIter {
    block: &[]u8,
    pos: usize,
    fn fromTrailerBlock(block: &[]u8): TrailerIter;
    fn next(_: auto): TrailerRef?;
}

export fn findTrailerBlockStart(body: &[]u8): usize?;
export class BodyRef {
    raw: &[]u8,
    fn fromBytes(raw: &[]u8): BodyRef;
    fn asBytes(): &[]u8;
    fn withoutTrailer(): &[]u8;
    fn trailers(): TrailerIter;
}

export class CommitMessageRef {
    title: &[]u8,
    body: (&[]u8)?,
    fn fromBytes(raw: &[]u8): CommitMessageRef;
    fn bodyRef(): BodyRef?;
    fn trailers(): TrailerIter;
    fn summary(out: &mut ObjList<u8>);
}

export class ExtraHeaderRef {
    name: &[]u8,
    value: &[]u8,
    fn new(name: &[]u8, value: &[]u8): ExtraHeaderRef;
    fn eql(other: ExtraHeaderRef): bool;
}

export class ExtraHeader {
    name: &[]u8,
    value: &[]u8,
    fn create(allocator: std.mem.Allocator, name: &[]u8, value: &[]u8): !ExtraHeader;
    fn freeOwned(_: auto, allocator: std.mem.Allocator);
    fn asRef(): ExtraHeaderRef;
}

export enum CommitTokenKind {
    Tree,
    Parent,
    Author,
    Committer,
    Encoding,
    ExtraHeader,
    MessageBody
}

export class CommitToken {
    ok: bool,
    kind: CommitTokenKind,
    name: &[]u8,
    value: &[]u8,
    oid: ObjectId,
    sig: SignatureRef,
    err: ObjectError,
    fn failure(err: ObjectError): CommitToken;
}

export enum CommitIterState {
    Tree,
    Parents,
    Author,
    Committer,
    Encoding,
    ExtraHeaders,
    MessageBody,
    Done
}

export class CommitRefIter {
    data: &[]u8,
    state: CommitIterState,
    fn fromBytes(data: &[]u8): CommitRefIter;
    fn next(_: auto): CommitToken?;
    fn treeId(_: auto): ObjectId?;
}

export class CommitRef {
    tree: &[]u8,
    tree_oid: ObjectId,
    parents: ObjList<ObjectId>,
    author: SignatureRef,
    committer: SignatureRef,
    encoding: (&[]u8)?,
    extra_headers: ObjList<ExtraHeaderRef>,
    message_raw: &[]u8,
    fn empty(): CommitRef;
    fn deinit(_: auto);
    fn treeId(): ObjectId;
    fn parentCount(): usize;
    fn messageRef(): CommitMessageRef;
    fn messageTitle(): &[]u8;
    fn trailers(): TrailerIter;
    fn extraHeader(name: &[]u8): (&[]u8)?;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
}

export class DecodeCommitResult {
    ok: bool,
    commit: CommitRef,
    err: ObjectError,
    fn success(c: CommitRef): DecodeCommitResult;
    fn failure(err: ObjectError): DecodeCommitResult;
}

export fn decodeCommitRef(data: &[]u8): DecodeCommitResult;
export class Commit {
    allocator: std.mem.Allocator,
    tree: ObjectId,
    parents: ObjList<ObjectId>,
    author: SignatureRef,
    committer: SignatureRef,
    encoding: (&[]u8)?,
    extra_headers: ObjList<ExtraHeader>,
    message_raw: &[]u8,
    fn create(allocator: std.mem.Allocator, tree: ObjectId, author: SignatureRef, committer: SignatureRef, message_raw: &[]u8): !Commit;
    fn deinit(_: auto);
    fn addParent(_: auto, parent: ObjectId);
    fn addExtraHeader(_: auto, name: &[]u8, value: &[]u8): !void;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
    fn objectId(hash_kind: HashKind): ObjectId;
}

export fn writeSignatureHeader(out: &mut ObjList<u8>, header_name: &[]u8, sig: SignatureRef): ObjectError;
export class TagMessageSplit {
    message_text: &[]u8,
    pgp_signature: (&[]u8)?,
}

export fn splitTagSignature(raw_message: &[]u8): TagMessageSplit;
export enum TagTokenKind {
    Target,
    TargetKind,
    Name,
    Tagger,
    Body
}

export class TagToken {
    ok: bool,
    kind: TagTokenKind,
    value: &[]u8,
    oid: ObjectId,
    target_kind: ObjectKind,
    tagger: SignatureRef?,
    pgp_signature: (&[]u8)?,
    err: ObjectError,
    fn failure(err: ObjectError): TagToken;
}

export enum TagIterState {
    Target,
    TargetKind,
    Name,
    Tagger,
    Body,
    Done
}

export class TagRefIter {
    data: &[]u8,
    state: TagIterState,
    fn fromBytes(data: &[]u8): TagRefIter;
    fn next(_: auto): TagToken?;
    fn targetId(_: auto): ObjectId?;
}

export class TagRef {
    target_hex: &[]u8,
    target: ObjectId,
    target_kind: ObjectKind,
    name: &[]u8,
    tagger: SignatureRef?,
    message_text: &[]u8,
    pgp_signature: (&[]u8)?,
    fn empty(): TagRef;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
    fn objectId(hash_kind: HashKind): ObjectId;
}

export class DecodeTagResult {
    ok: bool,
    tag: TagRef,
    err: ObjectError,
    fn success(t: TagRef): DecodeTagResult;
    fn failure(err: ObjectError): DecodeTagResult;
}

export fn decodeTagRef(data: &[]u8): DecodeTagResult;
export class Tag {
    allocator: std.mem.Allocator,
    target: ObjectId,
    target_kind: ObjectKind,
    name: &[]u8,
    tagger: SignatureRef?,
    message_text: &[]u8,
    pgp_signature: (&[]u8)?,
    fn create(allocator: std.mem.Allocator, target: ObjectId, target_kind: ObjectKind, name: &[]u8, tagger: SignatureRef?, message_text: &[]u8, pgp_signature: (&[]u8)?): !Tag;
    fn deinit(_: auto);
    fn asRef(): TagRef;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
    fn objectId(hash_kind: HashKind): ObjectId;
}

export class ObjectRef {
    kind: ObjectKind,
    blob: BlobRef,
    tree: TreeRef,
    commit: CommitRef,
    tag: TagRef,
    fn fromBlob(b: BlobRef): ObjectRef;
    fn fromTree(t: TreeRef): ObjectRef;
    fn fromCommit(c: CommitRef): ObjectRef;
    fn fromTag(t: TagRef): ObjectRef;
    fn deinit(_: auto);
    fn asBlob(): BlobRef?;
    fn asTree(): TreeRef?;
    fn asCommit(): CommitRef?;
    fn asTag(): TagRef?;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
    fn objectId(hash_kind: HashKind): ObjectId;
    fn looseHeader(): LooseHeaderBuf;
}

export class DecodeObjectResult {
    ok: bool,
    object: ObjectRef,
    err: ObjectError,
    fn success(obj: ObjectRef): DecodeObjectResult;
    fn failure(err: ObjectError): DecodeObjectResult;
}

export fn decodeObject(raw: ObjectData): DecodeObjectResult;
export enum SignatureFormat {
    OpenPgp,
    Ssh,
    X509,
    Unknown
}

export enum SignatureTrust {
    Ultimate,
    Fully,
    Marginal,
    Never,
    Undefined
}

export enum SignatureStatus {
    Good,
    Bad,
    GoodUntrusted,
    GoodExpired,
    GoodExpiredKey,
    GoodRevokedKey,
    ErrorChecking,
    NoSignature
}

export fn detectSignatureFormat(sig: &[]u8): SignatureFormat;
export fn validateSignatureArmor(sig: &[]u8): ObjectError;
export class ExtractedSignature {
    has_signature: bool,
    format: SignatureFormat,
    header_name: &[]u8,
    signature: ObjList<u8>,
    signed_payload: ObjList<u8>,
    fn none(): ExtractedSignature;
    fn deinit(_: auto);
    fn signatureBytes(): &[]u8;
    fn payloadBytes(): &[]u8;
}

export fn extractCommitSignature(raw_commit: &[]u8): ExtractedSignature;
export fn extractTagSignature(raw_tag: &[]u8): ExtractedSignature;
export fn attachCommitSignature(unsigned_commit: &[]u8, signature: &[]u8, out: &mut ObjList<u8>): ObjectError;
export fn attachTagSignature(unsigned_tag: &[]u8, signature: &[]u8, out: &mut ObjList<u8>): ObjectError;
export class SignatureVerification {
    status: SignatureStatus,
    format: SignatureFormat,
    trust: SignatureTrust,
    payload_size: usize,
    detail: &[]u8,
    fn checkCommitArmor(raw_commit: &[]u8): SignatureVerification;
}

export class ObjectHeader {
    kind: ObjectKind,
    size: u64,
    fn new(kind: ObjectKind, size: u64): ObjectHeader;
    fn eql(other: ObjectHeader): bool;
}

export class StoredObject {
    oid: ObjectId,
    kind: ObjectKind,
    data: &[]u8,
}

export class FindObjectResult {
    ok: bool,
    data: ObjectData,
    err: ObjectError,
    fn success(data: ObjectData): FindObjectResult;
    fn failure(err: ObjectError): FindObjectResult;
}

export class LookupPathResult {
    found: bool,
    entry: TreeEntryRef,
    err: ObjectError,
    fn hit(entry: TreeEntryRef): LookupPathResult;
    fn miss(err: ObjectError): LookupPathResult;
}

export class PeelResult {
    ok: bool,
    oid: ObjectId,
    kind: ObjectKind,
    hops: usize,
    err: ObjectError,
    fn success(oid: ObjectId, kind: ObjectKind, hops: usize): PeelResult;
    fn failure(err: ObjectError): PeelResult;
}

export class MemoryObjectStore {
    allocator: std.mem.Allocator,
    hash_kind: HashKind,
    objects: ObjList<StoredObject>,
    fn new(allocator: std.mem.Allocator, hash_kind: HashKind): MemoryObjectStore;
    fn deinit(_: auto);
    fn len(): usize;
    fn put(_: auto, kind: ObjectKind, payload: &[]u8): !ObjectId;
    fn putBlob(_: auto, bytes: &[]u8): !ObjectId;
    fn putTree(_: auto, raw_tree: &[]u8): !ObjectId;
    fn putCommit(_: auto, raw_commit: &[]u8): !ObjectId;
    fn putTag(_: auto, raw_tag: &[]u8): !ObjectId;
    fn contains(oid: ObjectId): bool;
    fn findHeader(oid: ObjectId): ObjectHeader?;
    fn find(oid: ObjectId): FindObjectResult;
    fn findBlob(oid: ObjectId): BlobRef?;
    fn findTree(oid: ObjectId): TreeRef?;
    fn findCommit(oid: ObjectId): CommitRef?;
    fn findTag(oid: ObjectId): TagRef?;
    fn lookupEntryByPath(root_tree_oid: ObjectId, path: &[]u8): LookupPathResult;
    fn peelTagToTarget(start_oid: ObjectId): PeelResult;
}

export class OwnedObject {
    allocator: std.mem.Allocator,
    kind: ObjectKind,
    blob: Blob?,
    tree: Tree?,
    commit: Commit?,
    tag: Tag?,
    fn fromBlob(allocator: std.mem.Allocator, b: Blob): OwnedObject;
    fn fromTree(allocator: std.mem.Allocator, t: Tree): OwnedObject;
    fn fromCommit(allocator: std.mem.Allocator, c: Commit): OwnedObject;
    fn fromTag(allocator: std.mem.Allocator, t: Tag): OwnedObject;
    fn fromRef(allocator: std.mem.Allocator, ref_obj: &ObjectRef): !OwnedObject;
    fn deinit(_: auto);
    fn isBlob(): bool;
    fn isTree(): bool;
    fn isCommit(): bool;
    fn isTag(): bool;
    fn tryAsBlob(): Blob?;
    fn tryAsTree(): Tree?;
    fn tryAsCommit(): Commit?;
    fn tryAsTag(): Tag?;
    fn writeTo(out: &mut ObjList<u8>): ObjectError;
    fn objectId(hash_kind: HashKind): ObjectId;
    fn looseHeader(): LooseHeaderBuf;
    fn writeLooseTo(out: &mut ObjList<u8>): ObjectError;
}

export fn decodeOwnedObject(allocator: std.mem.Allocator, raw: ObjectData): !OwnedObject?;
export enum GpgStatusKind {
    GoodSig,
    BadSig,
    ExpSig,
    ExpKeySig,
    RevKeySig,
    ErrSig,
    ValidSig,
    NoPubKey,
    TrustUltimate,
    TrustFully,
    TrustMarginal,
    TrustNever,
    TrustUndefined,
    Other
}

export class GpgStatusLine {
    kind: GpgStatusKind,
    keyword: &[]u8,
    args: &[]u8,
    fn parse(line: &[]u8): GpgStatusLine?;
}

export fn classifyGpgKeyword(kw: &[]u8): GpgStatusKind;
export class GpgVerifySummary {
    status: SignatureStatus,
    trust: SignatureTrust,
    key_id: &[]u8,
    signer: &[]u8,
    primary_fingerprint: &[]u8,
    has_valid_sig: bool,
    fn empty(): GpgVerifySummary;
    fn isTrusted(): bool;
}

export fn parseGpgStatusOutput(output: &[]u8): GpgVerifySummary;
export class AllowedSignerEntry {
    principals: &[]u8,
    key_type: &[]u8,
    public_key: &[]u8,
    namespaces: &[]u8,
    fn parseLine(line: &[]u8): AllowedSignerEntry?;
    fn matchesPrincipal(identity: &[]u8): bool;
}

export class SigningConfig {
    format: SignatureFormat,
    signing_key: &[]u8,
    program: &[]u8,
    armor: bool,
    fn gpg(signing_key: &[]u8): SigningConfig;
    fn ssh(signing_key: &[]u8): SigningConfig;
    fn isConfigured(): bool;
}

export class ExtraHeadersView {
    headers: &[]ExtraHeaderRef,
    fn fromSlice(headers: &[]ExtraHeaderRef): ExtraHeadersView;
    fn fromCommit(commit: &CommitRef): ExtraHeadersView;
    fn len(): usize;
    fn isEmpty(): bool;
    fn find(name: &[]u8): (&[]u8)?;
    fn findPos(name: &[]u8): usize?;
    fn findAll(name: &[]u8, out: &mut ObjList<[]const u8>): usize;
    fn has(name: &[]u8): bool;
    fn pgpSignature(out: &mut ObjList<u8>): bool;
    fn changeId(): (&[]u8)?;
    fn mergetagCount(): usize;
}

export class CommitFastSummary {
    ok: bool,
    tree: ObjectId,
    parent_count: usize,
    first_parent: ObjectId?,
    author: SignatureRef,
    committer: SignatureRef,
    message_raw: &[]u8,
    fn extract(raw_commit: &[]u8): CommitFastSummary;
    fn isRootCommit(): bool;
    fn isMergeCommit(): bool;
}

export fn extractCommitParents(raw_commit: &[]u8, out: &mut ObjList<ObjectId>): bool;
export fn extractCommitMessage(raw_commit: &[]u8): (&[]u8)?;
export enum TreeChangeKind {
    Added,
    Deleted,
    Modified
}

export class TreeChange {
    kind: TreeChangeKind,
    filename: &[]u8,
    old_mode: EntryMode?,
    new_mode: EntryMode?,
    old_oid: ObjectId?,
    new_oid: ObjectId?,
    fn added(e: TreeEntryRef): TreeChange;
    fn deleted(e: TreeEntryRef): TreeChange;
    fn modified(old_e: TreeEntryRef, new_e: TreeEntryRef): TreeChange;
}

export fn diffTreeRefs(old_tree: &TreeRef, new_tree: &TreeRef, out: &mut ObjList<TreeChange>): usize;
export class WalkedEntry {
    path: &[]u8,
    mode: EntryMode,
    oid: ObjectId,
    fn freeOwned(_: auto, allocator: std.mem.Allocator);
}

export fn walkTreeRecursive(allocator: std.mem.Allocator, store: &MemoryObjectStore, root_tree_oid: ObjectId, include_trees: bool, out: &mut ObjList<WalkedEntry>): !usize;
export fn freeWalkedEntries(allocator: std.mem.Allocator, list: &mut ObjList<WalkedEntry>);
export fn countTreeBlobs(store: &MemoryObjectStore, root_tree_oid: ObjectId): usize;
export class CommitWalkItem {
    oid: ObjectId,
    depth: usize,
    parent_count: usize,
    tree: ObjectId,
    committer_seconds: i64,
}

export class CommitAncestryWalker {
    store: &MemoryObjectStore,
    max_commits: usize,
    fn new(store: &MemoryObjectStore, max_commits: usize): CommitAncestryWalker;
    fn walk(tip: ObjectId, out: &mut ObjList<CommitWalkItem>): usize;
    fn walkFirstParent(tip: ObjectId, out: &mut ObjList<ObjectId>): usize;
    fn isAncestor(ancestor: ObjectId, descendant: ObjectId): bool;
    fn findMergeBase(a: ObjectId, b: ObjectId): ObjectId?;
    fn countReachable(tip: ObjectId): usize;
}

export enum ValidationSeverity {
    Ok,
    Warning,
    Error
}

export class ValidationReport {
    severity: ValidationSeverity,
    code: &[]u8,
    detail: &[]u8,
    fn passed(): ValidationReport;
    fn warn(code: &[]u8, detail: &[]u8): ValidationReport;
    fn err(code: &[]u8, detail: &[]u8): ValidationReport;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn validateTreeBytes(data: &[]u8, hash_kind: HashKind): ValidationReport;
export fn validateCommitBytes(data: &[]u8): ValidationReport;
export fn validateTagBytes(data: &[]u8): ValidationReport;
export fn validateLooseObject(loose_bytes: &[]u8, hash_kind: HashKind, expected_oid: ObjectId?): ValidationReport;
export class CommitBuilder {
    allocator: std.mem.Allocator,
    tree: ObjectId,
    parents: ObjList<ObjectId>,
    author: SignatureRef,
    committer: SignatureRef,
    encoding: (&[]u8)?,
    message_raw: &[]u8,
    extra_names: ObjList<[]const u8>,
    extra_values: ObjList<[]const u8>,
    fn new(allocator: std.mem.Allocator, tree: ObjectId, author: SignatureRef): CommitBuilder;
    fn deinit(_: auto);
    fn addParent(_: auto, parent: ObjectId);
    fn setCommitter(_: auto, committer: SignatureRef);
    fn setEncoding(_: auto, enc: &[]u8);
    fn setMessage(_: auto, msg: &[]u8);
    fn addExtraHeader(_: auto, name: &[]u8, value: &[]u8);
    fn build(): !Commit;
    fn writeToStore(store: &mut MemoryObjectStore): !ObjectId;
}

export class TagBuilder {
    allocator: std.mem.Allocator,
    target: ObjectId,
    target_kind: ObjectKind,
    name: &[]u8,
    tagger: SignatureRef?,
    message_text: &[]u8,
    pgp_signature: (&[]u8)?,
    fn new(allocator: std.mem.Allocator, target: ObjectId, target_kind: ObjectKind, name: &[]u8): TagBuilder;
    fn setTagger(_: auto, tagger: SignatureRef);
    fn setMessage(_: auto, msg: &[]u8);
    fn setSignature(_: auto, sig: &[]u8);
    fn build(): !Tag;
    fn writeToStore(store: &mut MemoryObjectStore): !ObjectId;
}

export class TreeBuilder {
    allocator: std.mem.Allocator,
    tree: Tree,
    fn new(allocator: std.mem.Allocator): TreeBuilder;
    fn deinit(_: auto);
    fn addBlob(_: auto, filename: &[]u8, oid: ObjectId): !void;
    fn addExecutable(_: auto, filename: &[]u8, oid: ObjectId): !void;
    fn addSubtree(_: auto, filename: &[]u8, oid: ObjectId): !void;
    fn addLink(_: auto, filename: &[]u8, oid: ObjectId): !void;
    fn addSubmodule(_: auto, filename: &[]u8, oid: ObjectId): !void;
    fn writeToStore(_: auto, store: &mut MemoryObjectStore): !ObjectId;
}

