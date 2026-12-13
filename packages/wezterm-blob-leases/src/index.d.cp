// Type definitions for CP

export class ContentId {
    hash: [32]u8,
    fn forBytes(bytes: &[]u8): ContentId;
    fn fromHashBytes(bytes: [32]u8): ContentId;
    fn asHashBytes(): [32]u8;
    fn eql(other: ContentId): bool;
    fn format(buf: []u8): &[]u8;
    fn formatPadded(buf: []u8): &[]u8;
}

export error BlobLeaseError { LeaseExpired, ContentNotFound, IoError, AlreadyInitializedStorage, StorageNotInit, StorageDirIoError, OutOfMemory }

export enum ErrorKind {
    LeaseExpired,
    ContentNotFound,
    Io,
    AlreadyInitializedStorage,
    StorageNotInit,
    StorageDirIoError
}

export class ErrorDetail {
    kind: ErrorKind,
    content_id: ContentId?,
    path: string,
    message: string,
    fn leaseExpired(): ErrorDetail;
    fn contentNotFound(id: ContentId): ErrorDetail;
    fn storageNotInit(): ErrorDetail;
    fn alreadyInitialized(): ErrorDetail;
    fn storageDirIoError(path: string, msg: string): ErrorDetail;
    fn format(buf: []u8): &[]u8;
}

export class LeaseId {
    uuid_val: Uuid,
    pid_val: u32,
    fn init(): LeaseId;
    fn fromParts(u: Uuid, p: u32): LeaseId;
    fn pid(): u32;
    fn uuid(): Uuid;
    fn eql(other: LeaseId): bool;
    fn format(buf: []u8): &[]u8;
}

export enum SeekFrom {
    Start,
    End,
    Current
}

export class BlobReader {
    data: []u8,
    pos: usize,
    alloc: std.mem.Allocator,
    content_id: ContentId,
    lease_id: LeaseId,
    notify_on_drop: bool,
    fn init(alloc: std.mem.Allocator, data: []u8, content_id: ContentId, lease_id: LeaseId, notify_on_drop: bool): BlobReader;
    fn fillBuf(_: auto): &[]u8;
    fn consume(_: auto, amount: usize);
    fn read(_: auto, buf: []u8): usize;
    fn seek(_: auto, whence: SeekFrom): u64 ! BlobLeaseError;
    fn deinit(_: auto);
}

export class BlobStorageVTable {
    storeFn: &(&mut anyopaque, ContentId, &[]u8, LeaseId) => void ! BlobLeaseError,
    leaseByContentFn: &(&mut anyopaque, ContentId, LeaseId) => void ! BlobLeaseError,
    getDataFn: &(&mut anyopaque, std.mem.Allocator, ContentId, LeaseId) => []u8 ! BlobLeaseError,
    getReaderFn: &(&mut anyopaque, std.mem.Allocator, ContentId, LeaseId) => BlobReader ! BlobLeaseError,
    adviseLeaseDroppedFn: &(&mut anyopaque, LeaseId, ContentId) => void ! BlobLeaseError,
    adviseOfPidFn: &(&mut anyopaque, u32) => void ! BlobLeaseError,
    advisePidTerminatedFn: &(&mut anyopaque, u32) => void ! BlobLeaseError,
}

export class BlobStorageHandle {
    ptr: &mut anyopaque,
    vtable: &BlobStorageVTable,
    fn store(content_id: ContentId, data: &[]u8, lease_id: LeaseId): void ! BlobLeaseError;
    fn leaseByContent(content_id: ContentId, lease_id: LeaseId): void ! BlobLeaseError;
    fn getData(alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): []u8 ! BlobLeaseError;
    fn getReader(alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): BlobReader ! BlobLeaseError;
    fn adviseLeaseDropped(lease_id: LeaseId, content_id: ContentId): void ! BlobLeaseError;
    fn adviseOfPid(pid_val: u32): void ! BlobLeaseError;
    fn advisePidTerminated(pid_val: u32): void ! BlobLeaseError;
}

export fn registerStorage(storage: BlobStorageHandle): void ! BlobLeaseError;
export fn getStorage(): BlobStorageHandle ! BlobLeaseError;
export fn clearStorage();
export class BlobLease {
    content_id_val: ContentId,
    lease_id_val: LeaseId,
    active: bool,
    fn makeLease(content_id: ContentId, lease_id: LeaseId): BlobLease;
    fn getData(alloc: std.mem.Allocator): []u8 ! BlobLeaseError;
    fn getReader(alloc: std.mem.Allocator): BlobReader ! BlobLeaseError;
    fn contentId(): ContentId;
    fn leaseId(): LeaseId;
    fn eql(other: BlobLease): bool;
    fn deinit(_: auto);
}

export fn serializeLeaseBytes(alloc: std.mem.Allocator, lease: &BlobLease): []u8 ! BlobLeaseError;
export fn deserializeLeaseBytes(data: &[]u8): BlobLease ! BlobLeaseError;
export fn serializeLeaseContentId(lease: &BlobLease): [32]u8;
export fn deserializeLeaseContentId(hash_bytes: [32]u8): BlobLease ! BlobLeaseError;
export class BlobManager {
    fn store(data: &[]u8): BlobLease ! BlobLeaseError;
    fn getByContentId(content_id: ContentId): BlobLease ! BlobLeaseError;
}

export class SimpleTempDir {
    alloc: std.mem.Allocator,
    root_path: []u8,
    refs: std.ArrayListUnmanaged(RefEntry),
    fn init(alloc: std.mem.Allocator): SimpleTempDir ! BlobLeaseError;
    fn initIn(alloc: std.mem.Allocator, base_dir: string): SimpleTempDir ! BlobLeaseError;
    fn rootPath(): string;
    fn refCount(content_id: ContentId): usize;
    fn pathForContent(alloc: std.mem.Allocator, content_id: ContentId): []u8 ! BlobLeaseError;
    fn addRef(_: auto, content_id: ContentId): void ! BlobLeaseError;
    fn delRef(_: auto, content_id: ContentId);
    fn storeBlob(_: auto, content_id: ContentId, data: &[]u8, _lease_id: LeaseId): void ! BlobLeaseError;
    fn leaseByContentBlob(_: auto, content_id: ContentId, _lease_id: LeaseId): void ! BlobLeaseError;
    fn getDataBlob(alloc: std.mem.Allocator, content_id: ContentId, _lease_id: LeaseId): []u8 ! BlobLeaseError;
    fn getReaderBlob(_: auto, alloc: std.mem.Allocator, content_id: ContentId, lease_id: LeaseId): BlobReader ! BlobLeaseError;
    fn adviseLeaseDroppedBlob(_: auto, _lease_id: LeaseId, content_id: ContentId): void ! BlobLeaseError;
    fn asStorage(_: auto): BlobStorageHandle;
    fn deinit(_: auto);
}

