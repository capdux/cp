// Type definitions for CP

export class ByteBuf {
    ptr: []u8,
    len: usize,
    cap: usize,
    fn new(): ByteBuf;
    fn fromSlice(bytes: &[]u8): ByteBuf;
    fn deinit(_: auto);
    fn clone(): ByteBuf;
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]u8;
    fn asMutSlice(_: auto): []u8;
    fn push(_: auto, b: u8);
    fn pushSlice(_: auto, bytes: &[]u8);
    fn writeOidHex(_: auto, oid_in: ObjectId);
}

export class RefList {
    ptr: []T,
    len: usize,
    cap: usize,
    fn new(): RefList<T>;
    fn deinit(_: auto);
    fn clear(_: auto);
    fn isEmpty(): bool;
    fn asSlice(): &[]T;
    fn push(_: auto, item: T);
    fn get(idx: usize): T?;
    fn getPtr(_: auto, idx: usize): (&mut T)?;
    fn set(_: auto, idx: usize, val: T);
}

export fn appendSlice(out: &mut ByteBuf, bytes: &[]u8);
export enum SharedPermissionsKind {
    Umask,
    Group,
    All
}

export class SharedPermissions {
    kind: SharedPermissionsKind,
    fn umask(): SharedPermissions;
    fn group(): SharedPermissions;
    fn all(): SharedPermissions;
}

export fn parentPath(path: &[]u8): &[]u8;
export fn dirCreateAll(path: &[]u8): bool;
export fn deleteFileIfExists(path: &[]u8): bool;
export enum DirEntryKind {
    File,
    Directory,
    Other
}

export class DirEntryInfo {
    name: ByteBuf,
    full_path: ByteBuf,
    kind: DirEntryKind,
    fn isDir(): bool;
    fn isFile(): bool;
    fn deinit(_: auto);
}

export fn readDirEntries(dir_path: &[]u8, out: &mut RefList<DirEntryInfo>): bool;
export fn removeDirTree(path: &[]u8): bool;
export fn removeEmptyUpward(start_dir: &[]u8, boundary_dir: &[]u8);
export fn isRegularFile(path: &[]u8): bool;
export fn isDirectory(path: &[]u8): bool;
export fn fileMtimeNanos(path: &[]u8): i128?;
export fn readFileToBuf(path: &[]u8, out: &mut ByteBuf): bool;
export enum LockFailKind {
    Immediately,
    AfterDurationWithBackoff
}

export class LockFail {
    kind: LockFailKind,
    timeout_ms: u64,
    fn immediately(): LockFail;
    fn afterDurationMs(ms: u64): LockFail;
}

export class RefLockMarker {
    lock_path: ByteBuf,
    resource_path: ByteBuf,
    boundary_dir: ByteBuf,
    has_boundary: bool,
    created_from_file: bool,
    active: bool,
    fn acquireToHoldResource(at_path: &[]u8, boundary_dir: (&[]u8)?): RefLockMarker?;
    fn resourcePath(): &[]u8;
    fn lockPath(): &[]u8;
    fn commit(_: auto): bool;
    fn rollback(_: auto);
    fn deinit(_: auto);
}

export class RefLockFile {
    file: std.Io.File,
    lock_path: ByteBuf,
    resource_path: ByteBuf,
    boundary_dir: ByteBuf,
    has_boundary: bool,
    active: bool,
    fn acquireToUpdateResource(at_path: &[]u8, boundary_dir: (&[]u8)?): RefLockFile?;
    fn resourcePath(): &[]u8;
    fn writeAll(_: auto, bytes: &[]u8): bool;
    fn close(_: auto): RefLockMarker;
    fn commit(_: auto): bool;
    fn rollback(_: auto);
    fn deinit(_: auto);
}

export enum ReferenceNameErrorKind {
    None,
    InvalidByte,
    StartsWithSlash,
    RepeatedSlash,
    RepeatedDot,
    LockFileSuffix,
    ReflogPortion,
    Asterisk,
    StartsWithDot,
    EndsWithDot,
    EndsWithSlash,
    Empty,
    SomeLowercase,
    Reserved
}

export class NameError {
    kind: ReferenceNameErrorKind,
    invalid_byte: u8,
    reserved_name: &[]u8,
    fn ok(): NameError;
    fn make(kind: ReferenceNameErrorKind): NameError;
    fn invalidByte(b: u8): NameError;
    fn reserved(name: &[]u8): NameError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn displayMessage(): &[]u8;
}

export class ValidateNameResult {
    ok: bool,
    value: &[]u8,
    err: NameError,
    fn success(v: &[]u8): ValidateNameResult;
    fn failure(e: NameError): ValidateNameResult;
}

export fn isPseudoRef(name: &[]u8): bool;
export fn validateReferenceName(path: &[]u8): ValidateNameResult;
export fn validateReferenceNamePartial(path: &[]u8): ValidateNameResult;
export fn isWindowsDeviceComponent(comp: &[]u8): bool;
export enum CategoryKind {
    Tag,
    LocalBranch,
    RemoteBranch,
    Note,
    PseudoRef,
    MainPseudoRef,
    MainRef,
    LinkedPseudoRef,
    LinkedRef,
    Bisect,
    Rewritten,
    WorktreePrivate
}

export class Category {
    kind: CategoryKind,
    worktree_name: &[]u8,
    fn tag(): Category;
    fn localBranch(): Category;
    fn remoteBranch(): Category;
    fn note(): Category;
    fn pseudoRef(): Category;
    fn mainPseudoRef(): Category;
    fn mainRef(): Category;
    fn linkedPseudoRef(name: &[]u8): Category;
    fn linkedRef(name: &[]u8): Category;
    fn bisect(): Category;
    fn rewritten(): Category;
    fn worktreePrivate(): Category;
    fn prefix(): &[]u8;
    fn isWorktreePrivate(): bool;
    fn isRemoteTrackingBranch(): bool;
    fn isPseudoRef(): bool;
    fn linkedWorktreeName(): (&[]u8)?;
    fn eql(other: Category): bool;
}

export class PartialNameRefResult {
    ok: bool,
    value: PartialNameRef,
    err: NameError,
    fn success(v: PartialNameRef): PartialNameRefResult;
    fn failure(e: NameError): PartialNameRefResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class PartialNameResult {
    ok: bool,
    value: PartialName,
    err: NameError,
    fn success(v: PartialName): PartialNameResult;
    fn failure(e: NameError): PartialNameResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class PartialNameRef {
    raw: &[]u8,
    fn newUnchecked(v: &[]u8): PartialNameRef;
    fn tryFrom(v: &[]u8): PartialNameRefResult;
    fn asBstr(): &[]u8;
    fn toPartialPath(): &[]u8;
    fn toOwned(): PartialName;
    fn looksLikeFullName(consider_pseudo_ref: bool): bool;
    fn constructFullNameBytes(inbetween: &[]u8, buf: &mut ByteBuf, consider_pseudo_ref: bool): &[]u8;
    fn eql(other: PartialNameRef): bool;
    fn eqlBytes(other: &[]u8): bool;
    fn cmp(other: PartialNameRef): Ordering;
}

export class PartialName {
    inner: ByteBuf,
    fn fromUnchecked(v: &[]u8): PartialName;
    fn tryFrom(v: &[]u8): PartialNameResult;
    fn deinit(_: auto);
    fn clone(): PartialName;
    fn asRef(): PartialNameRef;
    fn asBstr(): &[]u8;
    fn join(component: &[]u8): PartialNameResult;
    fn joinInPlace(_: auto, component: &[]u8): NameError?;
    fn eql(other: PartialName): bool;
    fn eqlBytes(other: &[]u8): bool;
    fn cmp(other: PartialName): Ordering;
}

export class CategoryAndShortName {
    category: Category,
    short_name: &[]u8,
}

export class FullNameRefResult {
    ok: bool,
    value: FullNameRef,
    err: NameError,
    fn success(v: FullNameRef): FullNameRefResult;
    fn failure(e: NameError): FullNameRefResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class FullNameResult {
    ok: bool,
    value: FullName,
    err: NameError,
    fn success(v: FullName): FullNameResult;
    fn failure(e: NameError): FullNameResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class FullNameRef {
    raw: &[]u8,
    fn newUnchecked(v: &[]u8): FullNameRef;
    fn tryFrom(v: &[]u8): FullNameRefResult;
    fn asPartialName(): PartialNameRef;
    fn toPath(): &[]u8;
    fn asBstr(): &[]u8;
    fn toOwned(): FullName;
    fn toOwnedWithBuffer(buf: &mut ByteBuf): FullName;
    fn shorten(): &[]u8;
    fn category(): Category?;
    fn categoryAndShortName(): CategoryAndShortName?;
    fn fileName(): &[]u8;
    fn eql(other: FullNameRef): bool;
    fn eqlBytes(other: &[]u8): bool;
    fn cmp(other: FullNameRef): Ordering;
}

export fn categoryToFullName(cat: Category, short_name: &[]u8): FullNameResult;
export class FullName {
    inner: ByteBuf,
    fn fromUnchecked(v: &[]u8): FullName;
    fn tryFrom(v: &[]u8): FullNameResult;
    fn deinit(_: auto);
    fn clone(): FullName;
    fn asRef(): FullNameRef;
    fn asPartialName(): PartialNameRef;
    fn toPath(): &[]u8;
    fn asBstr(): &[]u8;
    fn intoInner(_: auto): ByteBuf;
    fn prefixNamespaceBytes(_: auto, ns_prefix: &[]u8);
    fn stripNamespaceBytes(_: auto, ns_prefix: &[]u8);
    fn shorten(): &[]u8;
    fn category(): Category?;
    fn categoryAndShortName(): CategoryAndShortName?;
    fn fileName(): &[]u8;
    fn eql(other: FullName): bool;
    fn eqlRef(other: FullNameRef): bool;
    fn eqlBytes(other: &[]u8): bool;
    fn cmp(other: FullName): Ordering;
}

export class NamespaceResult {
    ok: bool,
    value: Namespace,
    err: NameError,
    fn success(v: Namespace): NamespaceResult;
    fn failure(e: NameError): NamespaceResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class Namespace {
    inner: ByteBuf,
    fn fromUnchecked(v: &[]u8): Namespace;
    fn deinit(_: auto);
    fn clone(): Namespace;
    fn intoBstring(_: auto): ByteBuf;
    fn asBstr(): &[]u8;
    fn toPath(): &[]u8;
    fn intoNamespacedPrefix(prefix: &[]u8): ByteBuf;
    fn intoNamespacedName(name: FullNameRef): FullName;
    fn prefixFullName(name: &mut FullName);
    fn stripFullName(name: &mut FullName);
    fn stripFromRef(name: FullNameRef): FullNameRef?;
    fn eql(other: Namespace): bool;
    fn eqlBytes(other: &[]u8): bool;
    fn cmp(other: Namespace): Ordering;
}

export fn expand(namespace_input: &[]u8): NamespaceResult;
export fn isHexDigit(b: u8): bool;
export fn hexHash(input: &mut &[]u8, object_hash: HashKind): (&[]u8)?;
export fn hexHashAny(input: &mut &[]u8): (&[]u8)?;
export fn newline(input: &mut &[]u8): (&[]u8)?;
export fn untilLineEndWithoutSeparator(input: &mut &[]u8): (&[]u8)?;
export enum LooseDecodeErrorKind {
    None,
    CorruptContent,
    UnsupportedBackend,
    InvalidSymbolicTarget
}

export class LooseDecodeError {
    kind: LooseDecodeErrorKind,
    message: &[]u8,
    target: &[]u8,
    fn ok(): LooseDecodeError;
    fn corrupt(msg: &[]u8): LooseDecodeError;
    fn unsupported(msg: &[]u8): LooseDecodeError;
    fn invalidTarget(target: &[]u8): LooseDecodeError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export enum ParsedLooseTargetKind {
    Id,
    Symbolic
}

export class ParsedLooseTarget {
    kind: ParsedLooseTargetKind,
    oid: ObjectId,
    symbolic: &[]u8,
}

export fn parseLooseRefContents(contents: &[]u8, object_hash: HashKind): ParsedLooseTarget?;
export fn validateSymbolicTarget(name: &[]u8): LooseDecodeError;
export enum Kind {
    Object,
    Symbolic
}

export class TargetRef {
    kind_val: Kind,
    oid_val: ObjectId,
    sym_val: FullNameRef,
    fn object(oid_in: ObjectId): TargetRef;
    fn fromOid(oid_in: Oid): TargetRef;
    fn symbolic(name: FullNameRef): TargetRef;
    fn kind(): Kind;
    fn tryId(): ObjectId?;
    fn id(): ObjectId;
    fn tryName(): FullNameRef?;
    fn intoOwned(): Target;
    fn eql(other: TargetRef): bool;
    fn cmp(other: TargetRef): Ordering;
}

export class Target {
    kind_val: Kind,
    oid_val: ObjectId,
    sym_val: FullName,
    fn object(oid_in: ObjectId): Target;
    fn symbolic(name: FullName): Target;
    fn fromRef(src: TargetRef): Target;
    fn deinit(_: auto);
    fn clone(): Target;
    fn kind(): Kind;
    fn isNull(): bool;
    fn toRef(): TargetRef;
    fn tryId(): ObjectId?;
    fn id(): ObjectId;
    fn tryName(): FullNameRef?;
    fn writeDisplay(out: &mut ByteBuf);
    fn writeLooseFileLine(out: &mut ByteBuf);
    fn eql(other: Target): bool;
    fn eqlRef(other: TargetRef): bool;
    fn cmp(other: Target): Ordering;
}

export class TargetDecodeResult {
    ok: bool,
    value: Target,
    err: LooseDecodeError,
    fn success(t: Target): TargetDecodeResult;
    fn failure(e: LooseDecodeError): TargetDecodeResult;
    fn deinit(_: auto);
}

export fn decodeLooseTarget(path_contents: &[]u8, object_hash: HashKind): TargetDecodeResult;
export class Reference {
    name: FullName,
    target: Target,
    peeled: ObjectId?,
    fn new(name: FullName, target: Target, peeled: ObjectId?): Reference;
    fn fromLoose(loose_ref: LooseReference): Reference;
    fn deinit(_: auto);
    fn clone(): Reference;
    fn intoLoose(_: auto): LooseReference;
    fn kind(): Kind;
    fn nameWithoutNamespace(ns: Namespace): FullNameRef?;
    fn stripNamespace(_: auto, ns: Namespace);
    fn eql(other: Reference): bool;
    fn eqlNameBytes(other: &[]u8): bool;
    fn eqlFullNameRef(other: FullNameRef): bool;
    fn cmp(other: Reference): Ordering;
}

export class LooseReferenceResult {
    ok: bool,
    value: LooseReference,
    err: LooseDecodeError,
    fn success(v: LooseReference): LooseReferenceResult;
    fn failure(e: LooseDecodeError): LooseReferenceResult;
    fn deinit(_: auto);
}

export class LooseReference {
    name: FullName,
    target: Target,
    fn tryFromPath(name: FullName, path_contents: &[]u8, object_hash: HashKind): LooseReferenceResult;
    fn deinit(_: auto);
    fn clone(): LooseReference;
    fn intoReference(_: auto): Reference;
    fn kind(): Kind;
    fn eql(other: LooseReference): bool;
    fn eqlNameBytes(other: &[]u8): bool;
}

export fn compareRefNameBytes(a: &[]u8, b: &[]u8): Ordering;
export fn compareFullNameRefs(a: FullNameRef, b: FullNameRef): Ordering;
export fn compareFullNames(a: FullName, b: FullName): Ordering;
export fn comparePartialNameRefs(a: PartialNameRef, b: PartialNameRef): Ordering;
export fn fullNameEqlRef(owned: FullName, borrowed: FullNameRef): bool;
export fn fullNameEqlBytes(owned: FullName, bytes: &[]u8): bool;
export fn fullNameRefEqlBytes(borrowed: FullNameRef, bytes: &[]u8): bool;
export fn partialNameEqlRef(owned: PartialName, borrowed: PartialNameRef): bool;
export fn partialNameEqlBytes(owned: PartialName, bytes: &[]u8): bool;
export fn partialNameRefEqlBytes(borrowed: PartialNameRef, bytes: &[]u8): bool;
export fn namespaceEqlBytes(ns: Namespace, bytes: &[]u8): bool;
export fn referenceHasName(r: Reference, bytes: &[]u8): bool;
export fn referenceHasFullName(r: Reference, name: FullNameRef): bool;
export fn looseReferenceHasName(r: LooseReference, bytes: &[]u8): bool;
export fn looseReferenceHasFullName(r: LooseReference, name: FullNameRef): bool;
export fn refNamesEqlIgnoreAsciiCase(a: &[]u8, b: &[]u8): bool;
export enum LogLineErrorKind {
    None,
    MalformedLine,
    InvalidSignature,
    MessageContainsNewline,
    SignatureWriteError
}

export class LogLineError {
    kind: LogLineErrorKind,
    message: &[]u8,
    input: &[]u8,
    line_number: usize,
    from_end: bool,
    fn ok(): LogLineError;
    fn malformed(input: &[]u8): LogLineError;
    fn invalidSignature(input: &[]u8): LogLineError;
    fn messageNewline(): LogLineError;
    fn signatureWrite(): LogLineError;
    fn withPosition(line_num: usize, is_from_end: bool): LogLineError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn writeSignatureRefToBuf(out: &mut ByteBuf, sig: SignatureRef): bool;
export class OwnedSignature {
    name: ByteBuf,
    email: ByteBuf,
    time: ByteBuf,
    fn default(): OwnedSignature;
    fn new(name: &[]u8, email: &[]u8, time: &[]u8): OwnedSignature;
    fn fromRef(sig: SignatureRef): OwnedSignature;
    fn deinit(_: auto);
    fn clone(): OwnedSignature;
    fn toRef(): SignatureRef;
    fn writeTo(out: &mut ByteBuf): bool;
    fn eql(other: OwnedSignature): bool;
}

export class LineRefResult {
    ok: bool,
    value: LineRef,
    err: LogLineError,
    fn success(v: LineRef): LineRefResult;
    fn failure(e: LogLineError): LineRefResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class LineResult {
    ok: bool,
    value: Line,
    err: LogLineError,
    fn success(v: Line): LineResult;
    fn failure(e: LogLineError): LineResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class LineRef {
    previous_oid_hex: &[]u8,
    new_oid_hex: &[]u8,
    signature: SignatureRef,
    message: &[]u8,
    fn fromBytes(input: &[]u8): LineRefResult;
    fn previousOid(): ObjectId;
    fn newOid(): ObjectId;
    fn toOwned(): Line;
    fn eql(other: LineRef): bool;
}

export fn checkLogMessageNewlines(input: &[]u8): LogLineError;
export class Line {
    previous_oid: ObjectId,
    new_oid: ObjectId,
    signature: OwnedSignature,
    message: ByteBuf,
    fn new(previous_oid: ObjectId, new_oid: ObjectId, signature: OwnedSignature, message: &[]u8): Line;
    fn fromRef(r: LineRef): Line;
    fn deinit(_: auto);
    fn clone(): Line;
    fn messageBytes(): &[]u8;
    fn writeTo(out: &mut ByteBuf): LogLineError;
    fn eql(other: Line): bool;
}

export enum WriteReflog {
    Always,
    Normal,
    Disable
}

export enum ReflogErrorKind {
    None,
    InvalidRefName,
    MissingCommitter,
    IoError,
    BufferTooSmall,
    InvalidLine,
    MessageContainsNewline
}

export class ReflogError {
    kind: ReflogErrorKind,
    message: &[]u8,
    fn ok(): ReflogError;
    fn make(kind: ReflogErrorKind, msg: &[]u8): ReflogError;
    fn missingCommitter(): ReflogError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class ForwardLogIter {
    data: &[]u8,
    cursor: usize,
    line_number: usize,
    fn init(lines: &[]u8): ForwardLogIter;
    fn next(_: auto): LineRefResult?;
}

export class ReverseLogIter {
    data: &[]u8,
    end_pos: usize,
    count: usize,
    fn init(lines: &[]u8): ReverseLogIter;
    fn next(_: auto): LineResult?;
}

export class FileReverseLogIter {
    fd: std.posix.fd_t,
    file_pos: u64,
    buf: []u8,
    has_last_nl: bool,
    last_nl_pos: usize,
    count: usize,
    active: bool,
    fn initFromFd(fd: std.posix.fd_t, buf: []u8): FileReverseLogIterResult;
    fn deinit(_: auto);
    fn next(_: auto): LineResult?;
}

export class FileReverseLogIterResult {
    ok: bool,
    value: FileReverseLogIter,
    err: ReflogError,
    fn success(it: FileReverseLogIter): FileReverseLogIterResult;
    fn failure(e: ReflogError): FileReverseLogIterResult;
}

export fn shouldAutocreateReflog(relative_ref_name: &[]u8): bool;
export fn openForwardLogIter(log_path: &[]u8, buf: &mut ByteBuf): ForwardLogIter?;
export fn openReverseLogIter(log_path: &[]u8, buf: &mut ByteBuf): ReverseLogIter?;
export fn createOrAppendReflog(log_path: &[]u8, relative_name: &[]u8, write_reflog: WriteReflog, _shared_perms: SharedPermissions, previous_oid: ObjectId?, new_oid: ObjectId, committer: SignatureRef?, message: &[]u8, force_create_reflog: bool): ReflogError;
export enum PackedPeeled {
    Unspecified,
    Partial,
    Fully
}

export class PackedHeader {
    peeled: PackedPeeled,
    sorted: bool,
    fn default(): PackedHeader;
    fn eql(other: PackedHeader): bool;
}

export enum PackedErrorKind {
    None,
    InvalidHeader,
    MalformedRecord,
    InvalidRefName,
    NotFound,
    IoError,
    ObjectNotFound,
    TagDecodeError,
    LockError,
    SymbolicInPacked
}

export class PackedError {
    kind: PackedErrorKind,
    message: &[]u8,
    line_number: usize,
    fn ok(): PackedError;
    fn make(kind: PackedErrorKind, msg: &[]u8): PackedError;
    fn atLine(kind: PackedErrorKind, msg: &[]u8, line_num: usize): PackedError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export fn decodePackedHeader(input: &mut &[]u8): PackedHeader?;
export class PackedReference {
    name: FullNameRef,
    target_hex: &[]u8,
    object_hex: (&[]u8)?,
    fn target(): ObjectId;
    fn object(): ObjectId;
    fn toReference(): Reference;
    fn toReferenceWithBuffer(name_buf: &mut ByteBuf): Reference;
    fn eql(other: PackedReference): bool;
}

export class PackedReferenceResult {
    ok: bool,
    value: PackedReference,
    err: PackedError,
    fn success(v: PackedReference): PackedReferenceResult;
    fn failure(e: PackedError): PackedReferenceResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class PackedRecordItem {
    ok: bool,
    reference: PackedReference,
    raw_record: &[]u8,
    err: PackedError,
}

export fn decodePackedReference(input: &mut &[]u8, object_hash: HashKind): PackedReferenceResult;
export fn nameAtRecordStart(input: &[]u8, object_hash: HashKind): (&[]u8)?;
export fn recordStartAtOffset(input: &[]u8, offset: usize): usize;
export fn recordAtOffset(input: &[]u8, offset: usize): &[]u8;
export fn transformFullNameForLookup(name: FullNameRef): FullNameRef?;
export class BinarySearchResult {
    found: bool,
    offset: usize,
    parse_failure: bool,
}

export class PackedIter {
    cursor: &[]u8,
    object_hash: HashKind,
    current_line: usize,
    prefix: (&[]u8)?,
    fn init(packed_bytes: &[]u8, object_hash: HashKind): PackedIterResult;
    fn initWithPrefix(packed_bytes: &[]u8, object_hash: HashKind, prefix: (&[]u8)?): PackedIterResult;
    fn next(_: auto): PackedReferenceResult?;
    fn nextWithRecord(_: auto): PackedRecordItem?;
    fn peek(): PackedReferenceResult?;
}

export class PackedIterResult {
    ok: bool,
    value: PackedIter,
    err: PackedError,
    fn success(it: PackedIter): PackedIterResult;
    fn failure(e: PackedError): PackedIterResult;
}

export class PackedBufferResult {
    ok: bool,
    value: PackedBuffer,
    err: PackedError,
    fn success(b: PackedBuffer): PackedBufferResult;
    fn failure(e: PackedError): PackedBufferResult;
    fn deinit(_: auto);
}

export class PackedBuffer {
    data: ByteBuf,
    object_hash: HashKind,
    offset: usize,
    path: ByteBuf,
    fn open(path: &[]u8, object_hash: HashKind): PackedBufferResult;
    fn fromBytes(bytes: &[]u8, object_hash: HashKind): PackedBufferResult;
    fn fromOwnedBytes(raw_data: ByteBuf, path_str: &[]u8, object_hash: HashKind): PackedBufferResult;
    fn deinit(_: auto);
    fn asBytes(): &[]u8;
    fn pathStr(): &[]u8;
    fn binarySearchBy(full_name: &[]u8): BinarySearchResult;
    fn tryFindFullName(name: FullNameRef): PackedReferenceResult?;
    fn tryFind(name_bytes: &[]u8): PackedReferenceResult?;
    fn find(name_bytes: &[]u8): PackedReferenceResult;
    fn iter(): PackedIterResult;
    fn iterPrefixed(prefix: &[]u8): PackedIterResult;
}

export fn writePackedRefBytes(out: &mut ByteBuf, pref: PackedReference, raw_record: &[]u8);
export class PackedEdit {
    name: FullName,
    is_delete: bool,
    target_oid: ObjectId,
    peeled: ObjectId?,
    fn update(name: FullName, oid_in: ObjectId, peeled: ObjectId?): PackedEdit;
    fn delete(name: FullName): PackedEdit;
    fn deinit(_: auto);
    fn clone(): PackedEdit;
}

export fn peelTagChainInMemoryStore(oid_in: ObjectId, objects: &mut MemoryObjectStore): ObjectId?;
export class PackedTransaction {
    buffer: (&PackedBuffer)?,
    edits: RefList<PackedEdit>,
    prepared: bool,
    lock: RefLockFile?,
    closed_lock: RefLockMarker?,
    precompose_unicode: bool,
    namespace: Namespace?,
    fn init(packed_refs_path: &[]u8, buffer: (&PackedBuffer)?, _lock_mode: LockFail, _shared_perms: SharedPermissions, precompose_unicode: bool, namespace: Namespace?): PackedTransactionResult;
    fn deinit(_: auto);
    fn prepare(_: auto, input_edits: &[]PackedEdit, objects: (&mut MemoryObjectStore)?): PackedError;
    fn commit(_: auto): PackedError;
}

export class PackedTransactionResult {
    ok: bool,
    value: PackedTransaction,
    err: PackedError,
    fn success(tx: PackedTransaction): PackedTransactionResult;
    fn failure(e: PackedError): PackedTransactionResult;
    fn deinit(_: auto);
}

export class InitOptions {
    write_reflog: WriteReflog,
    precompose_unicode: bool,
    prohibit_windows_device_names: bool,
    object_hash: HashKind,
    shared_repository_permissions: SharedPermissions,
    fn default(): InitOptions;
}

export enum StoreErrorKind {
    None,
    NotFound,
    InvalidRefName,
    ReferenceDecode,
    SymbolicCycle,
    DepthLimitExceeded,
    ObjectNotFound,
    TagDecodeError,
    ReservedWindowsDeviceName,
    PackedError,
    IoError,
    OutOfMemory
}

export class StoreError {
    kind: StoreErrorKind,
    message: &[]u8,
    fn ok(): StoreError;
    fn make(kind: StoreErrorKind, msg: &[]u8): StoreError;
    fn notFound(): StoreError;
    fn isOk(): bool;
    fn isErr(): bool;
    fn isNotFound(): bool;
}

export class FindResult {
    ok: bool,
    found: bool,
    value: Reference,
    err: StoreError,
    fn some(r: Reference): FindResult;
    fn none(): FindResult;
    fn failure(e: StoreError): FindResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class LooseFindResult {
    ok: bool,
    found: bool,
    value: LooseReference,
    err: StoreError,
    fn some(r: LooseReference): LooseFindResult;
    fn none(): LooseFindResult;
    fn failure(e: StoreError): LooseFindResult;
    fn isOk(): bool;
    fn isErr(): bool;
    fn deinit(_: auto);
}

export class PeelResult {
    ok: bool,
    value: ObjectId,
    err: StoreError,
    fn success(oid_in: ObjectId): PeelResult;
    fn failure(e: StoreError): PeelResult;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class BaseAndRelativeName {
    base_dir: ByteBuf,
    relative_name: ByteBuf,
    fn deinit(_: auto);
}

export class LooseEntry {
    path: ByteBuf,
    name: FullName,
    fn deinit(_: auto);
}

export class SortedLoosePaths {
    entries: RefList<LooseEntry>,
    cursor: usize,
    fn collect(start_dir: &[]u8, base_dir: &[]u8, prefix: (&[]u8)?, suffix: (&[]u8)?, skip_worktree_private: bool): SortedLoosePaths;
    fn deinit(_: auto);
    fn peekName(_: auto): FullNameRef?;
    fn peekEntry(_: auto): (&mut LooseEntry)?;
    fn advance(_: auto);
    fn remaining(): usize;
}

export class LooseThenPacked {
    object_hash: HashKind,
    namespace: Namespace?,
    iter_git_dir: SortedLoosePaths,
    has_common_dir: bool,
    iter_common_dir: SortedLoosePaths,
    has_packed: bool,
    iter_packed: PackedIter,
    next_packed: PackedReferenceResult?,
    scratch_buf: ByteBuf,
    fn deinit(_: auto);
    fn readLooseEntry(_: auto, entry: &mut LooseEntry): FindResult;
    fn takePacked(_: auto): FindResult;
    fn next(_: auto): FindResult?;
    fn consumeLoose(_: auto, source: u8): FindResult;
}

export class FileStore {
    alloc: std.mem.Allocator,
    git_dir: ByteBuf,
    common_dir: ByteBuf,
    has_common_dir: bool,
    object_hash: HashKind,
    packed_buffer_mmap_threshold: u64,
    write_reflog: WriteReflog,
    shared_repository_permissions: SharedPermissions,
    namespace: Namespace?,
    prohibit_windows_device_names: bool,
    precompose_unicode: bool,
    cached_packed: PackedBuffer?,
    cached_packed_mtime: i128,
    fn at(alloc: std.mem.Allocator, git_dir: &[]u8, opts: InitOptions): FileStore;
    fn atLinkedWorktree(alloc: std.mem.Allocator, git_dir: &[]u8, common_dir: &[]u8, opts: InitOptions): FileStore;
    fn deinit(_: auto);
    fn setNamespace(_: auto, ns: Namespace?);
    fn gitDir(): &[]u8;
    fn commonDir(): (&[]u8)?;
    fn commonDirResolved(): &[]u8;
    fn setPackedBufferMmapThreshold(_: auto, bytes: u64): u64;
    fn packedRefsPath(): ByteBuf;
    fn refreshPackedBuffer(_: auto): StoreError;
    fn cachedPackedBuffer(): (&PackedBuffer)?;
    fn toBaseDirAndRelativeName(name: FullNameRef, is_reflog: bool): BaseAndRelativeName;
    fn referencePath(name: FullNameRef): ByteBuf;
    fn reflogBaseAndRelativePath(name: FullNameRef): BaseAndRelativeName;
    fn reflogPath(name: FullNameRef): ByteBuf;
    fn checkWindowsDeviceName(name: FullNameRef): StoreError;
    fn refContents(name: FullNameRef, out: &mut ByteBuf): StoreError;
    fn findInner(inbetween: &[]u8, partial_name: PartialNameRef, packed_buf: (&PackedBuffer)?, path_buf: &mut ByteBuf, consider_pseudo_ref: bool): FindResult;
    fn tryFindPacked(partial_bytes: &[]u8, packed_buf: (&PackedBuffer)?): FindResult;
    fn tryFind(_: auto, partial_bytes: &[]u8): FindResult;
    fn find(_: auto, partial_bytes: &[]u8): FindResult;
    fn findPacked(partial_bytes: &[]u8, packed_buf: (&PackedBuffer)?): FindResult;
    fn tryFindLoose(partial_bytes: &[]u8): LooseFindResult;
    fn findLoose(partial_bytes: &[]u8): LooseFindResult;
    fn followPacked(ref_val: Reference, packed_buf: (&PackedBuffer)?): FindResult;
    fn follow(_: auto, ref_val: Reference): FindResult;
    fn followToObjectPacked(ref_ptr: &mut Reference, packed_buf: (&PackedBuffer)?): PeelResult;
    fn followToObject(_: auto, ref_ptr: &mut Reference): PeelResult;
    fn peelToIdPacked(ref_ptr: &mut Reference, objects: &mut MemoryObjectStore, packed_buf: (&PackedBuffer)?): PeelResult;
    fn peelToId(_: auto, ref_ptr: &mut Reference, objects: &mut MemoryObjectStore): PeelResult;
    fn isPristine(default_ref: FullNameRef): bool?;
    fn reflogExists(name: FullNameRef): bool;
    fn reflogIter(name: FullNameRef, buf: &mut ByteBuf): ForwardLogIter?;
    fn reflogIterRev(name: FullNameRef, buf: &mut ByteBuf): ReverseLogIter?;
    fn reflogCreateOrAppend(name: FullNameRef, previous_oid: ObjectId?, new_oid: ObjectId, committer: SignatureRef?, message: &[]u8, force_create_reflog: bool): ReflogError;
    fn looseIter(): LooseThenPacked;
    fn looseIterPrefixed(prefix: &[]u8): LooseThenPacked;
    fn iterAll(_: auto): LooseThenPacked;
    fn iterPrefixed(_: auto, prefix: &[]u8): LooseThenPacked;
    fn iterPseudo(): LooseThenPacked;
    fn iterPacked(packed_buf: (&PackedBuffer)?): LooseThenPacked;
    fn iterPrefixedPacked(prefix: &[]u8, packed_buf: (&PackedBuffer)?): LooseThenPacked;
}

export class GeneralStore {
    file_store: FileStore,
    fn at(alloc: std.mem.Allocator, git_dir: &[]u8, opts: InitOptions): GeneralStore;
    fn deinit(_: auto);
    fn toHandle(_: auto): StoreHandle;
}

export class StoreHandle {
    store: &mut FileStore,
    fn tryFind(partial: &[]u8): FindResult;
    fn find(partial: &[]u8): FindResult;
}

export enum RefLog {
    AndReference,
    Only
}

export class LogChange {
    mode: RefLog,
    force_create_reflog: bool,
    message: ByteBuf,
    fn default(): LogChange;
    fn withMessage(msg: &[]u8): LogChange;
    fn deinit(_: auto);
    fn clone(): LogChange;
    fn messageBytes(): &[]u8;
}

export enum PreviousValueKind {
    Any,
    MustExist,
    MustNotExist,
    MustExistAndMatch,
    ExistingMustMatch
}

export class PreviousValue {
    kind: PreviousValueKind,
    target: Target,
    fn any(): PreviousValue;
    fn mustExist(): PreviousValue;
    fn mustNotExist(): PreviousValue;
    fn mustExistAndMatch(expected: Target): PreviousValue;
    fn existingMustMatch(expected: Target): PreviousValue;
    fn deinit(_: auto);
    fn clone(): PreviousValue;
    fn targetRef(): TargetRef?;
    fn eql(other: PreviousValue): bool;
}

export enum ChangeKind {
    Update,
    Delete
}

export class Change {
    kind: ChangeKind,
    log: LogChange,
    expected: PreviousValue,
    new_target: Target,
    delete_log: RefLog,
    fn update(log: LogChange, expected: PreviousValue, new_target: Target): Change;
    fn delete(expected: PreviousValue, log: RefLog): Change;
    fn deinit(_: auto);
    fn clone(): Change;
    fn newValue(): TargetRef?;
    fn previousValue(): TargetRef?;
}

export class RefEdit {
    change: Change,
    name: FullName,
    deref: bool,
    fn new(name: FullName, change: Change): RefEdit;
    fn update(name: FullName, new_target: Target, expected: PreviousValue, reflog_message: &[]u8): RefEdit;
    fn updateWithLog(name: FullName, new_target: Target, expected: PreviousValue, log: LogChange): RefEdit;
    fn delete(name: FullName, expected: PreviousValue): RefEdit;
    fn deleteWithLog(name: FullName, expected: PreviousValue, log: RefLog): RefEdit;
    fn withDeref(deref_flag: bool): RefEdit;
    fn deinit(_: auto);
    fn clone(): RefEdit;
}

export enum PackedRefsMode {
    DeletionsOnly,
    DeletionsAndNonSymbolicUpdates,
    DeletionsAndNonSymbolicUpdatesRemoveLooseSourceReference
}

export enum TransactionErrorKind {
    None,
    DuplicateEdit,
    SymbolicCycle,
    NotFound,
    MustNotExist,
    ReferenceOutOfDate,
    ReservedWindowsDeviceName,
    LockAcquireFailed,
    LockCommitFailed,
    ReflogError,
    MissingCommitter,
    PackedTransactionError,
    IoError,
    InvalidConstraint
}

export class TransactionError {
    kind: TransactionErrorKind,
    message: &[]u8,
    fn ok(): TransactionError;
    fn make(kind: TransactionErrorKind, msg: &[]u8): TransactionError;
    fn isOk(): bool;
    fn isErr(): bool;
}

export class TransactionEdit {
    update: RefEdit,
    lock: RefLockMarker?,
    parent_index: usize?,
    leaf_referent_previous_oid: ObjectId?,
    fn deinit(_: auto);
}

export class CommitResult {
    ok: bool,
    edits: RefList<RefEdit>,
    err: TransactionError,
    fn success(edits: RefList<RefEdit>): CommitResult;
    fn failure(e: TransactionError): CommitResult;
    fn deinit(_: auto);
}

export fn assureOneNameHasOneEdit(edits: &mut RefList<TransactionEdit>): TransactionError;
export fn extendWithSplitsOfSymbolicRefs(store: &mut FileStore, edits: &mut RefList<TransactionEdit>): TransactionError;
export class FileTransaction {
    store: &mut FileStore,
    packed_refs_mode: PackedRefsMode,
    objects: (&mut MemoryObjectStore)?,
    packed_tx: PackedTransaction?,
    updates: RefList<TransactionEdit>,
    prepared: bool,
    fn init(store: &mut FileStore): FileTransaction;
    fn withPackedRefs(mode: PackedRefsMode, objects: (&mut MemoryObjectStore)?): FileTransaction;
    fn deinit(_: auto);
    fn prepare(_: auto, edits: &[]RefEdit, ref_lock_mode: LockFail, packed_lock_mode: LockFail): TransactionError;
    fn rollbackAllLocks(_: auto);
    fn commit(_: auto, committer: SignatureRef?): CommitResult;
}

