// packages/wezterm-blob-leases/src/manager.cp
import { ContentId } from "./content_id.cp";
import { LeaseId } from "./lease_id.cp";
import { BlobLease } from "./lease.cp";
import { BlobLeaseError } from "./error.cp";
import { getStorage } from "./storage.cp";

pub struct BlobManager {
    /// Store data into the store, de-duplicating it and returning a BlobLease.
    static fn store(data: []const u8): BlobLease ! BlobLeaseError {
        const storage = try getStorage();
        const lease_id = LeaseId.init();
        const content_id = ContentId.forBytes(data);
        try storage.store(content_id, data, lease_id);
        return BlobLease.makeLease(content_id, lease_id);
    }

    /// Attempt to resolve an existing blob by content id.
    static fn getByContentId(content_id: ContentId): BlobLease ! BlobLeaseError {
        const storage = try getStorage();
        const lease_id = LeaseId.init();
        try storage.leaseByContent(content_id, lease_id);
        return BlobLease.makeLease(content_id, lease_id);
    }
}
