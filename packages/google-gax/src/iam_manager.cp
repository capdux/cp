// packages/google-gax/src/iam_manager.cp
// Full `google.iam.v1.IAMPolicy` service engine (`src/iamService.js`):
// GetIamPolicy, SetIamPolicy with ETag optimistic concurrency, TestIamPermissions, AuditConfig, and policy diffs.

const std = @import("std");
import { eqIgnoreCase } from "cap:ascii";
import { IamPolicy, IamBinding, CelExpr } from "./services_iam_loc.cp";
import { Status } from "./status.cp";

/// `google.iam.v1.AuditLogConfig.LogType`.
pub enum AuditLogType {
    LogTypeUnspecified = 0,
    AdminRead = 1,
    DataWrite = 2,
    DataRead = 3,
}

/// `google.iam.v1.AuditLogConfig` entry.
pub struct AuditLogConfig {
    pub logType: AuditLogType = AuditLogType.AdminRead;
    pub exemptedMembers: std.ArrayListUnmanaged(string) = .empty,

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.exemptedMembers.deinit(alloc);
    }

    pub fn isExempted(member: string): bool {
        let i: usize = 0;
        while (i < _.exemptedMembers.items.len) {
            if (std.mem.eql(u8, _.exemptedMembers.items[i], member)) return true;
            i += 1;
        }
        return false;
    }
}

/// Role-to-permission mapping entry for `TestIamPermissions`.
pub struct RolePermissionDef {
    pub role: string = "";
    pub permission: string = "";
}

/// Result of `SetIamPolicy` with optimistic ETag concurrency verification.
pub struct SetPolicyOutcome {
    pub status: Status = Status.OK;
    pub newEtag: string = "";
    pub errorMessage: string = "";
}

/// Stored IAM policy record bound to a resource name.
pub struct ResourcePolicyRecord {
    pub resource: string = "";
    pub policy: IamPolicy = IamPolicy.init(1, "etag-1");
    pub revision: u64 = 1;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        _.policy.deinit(alloc);
    }
}

/// Full in-memory `google.iam.v1.IAMPolicy` manager (`src/iamService.js`).
pub struct IamPolicyManager {
    pub records: std.ArrayListUnmanaged(ResourcePolicyRecord);
    pub rolePerms: std.ArrayListUnmanaged(RolePermissionDef);
    pub auditConfigs: std.ArrayListUnmanaged(AuditLogConfig);

    pub static fn init(): IamPolicyManager {
        return IamPolicyManager{
            records: .empty,
            rolePerms: .empty,
            auditConfigs: .empty,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        let i: usize = 0;
        while (i < _.records.items.len) {
            _.records.items[i].deinit(alloc);
            i += 1;
        }
        _.records.deinit(alloc);
        _.rolePerms.deinit(alloc);
        i = 0;
        while (i < _.auditConfigs.items.len) {
            _.auditConfigs.items[i].deinit(alloc);
            i += 1;
        }
        _.auditConfigs.deinit(alloc);
    }

    /// Define a permission granted by an IAM role (for `testIamPermissions`).
    pub fn defineRolePermission(*_, alloc: std.mem.Allocator, role: string, permission: string): void! {
        try _.rolePerms.append(alloc, RolePermissionDef{ role: role, permission: permission });
    }

    /// Add an audit log configuration rule.
    pub fn addAuditConfig(*_, alloc: std.mem.Allocator, cfg: AuditLogConfig): void! {
        try _.auditConfigs.append(alloc, cfg);
    }

    fn findRecordIndex(resource: string): usize? {
        let i: usize = 0;
        while (i < _.records.items.len) {
            if (std.mem.eql(u8, _.records.items[i].resource, resource)) return i;
            i += 1;
        }
        return null;
    }

    /// `GetIamPolicy(resource, requestedPolicyVersion)`.
    pub fn getIamPolicy(resource: string): IamPolicy? {
        if (idx := _.findRecordIndex(resource)) {
            return _.records.items[idx].policy;
        }
        return null;
    }

    /// `SetIamPolicy(resource, policy)` with ETag concurrency check.
    pub fn setIamPolicy(*_, alloc: std.mem.Allocator, resource: string, newPolicy: IamPolicy): SetPolicyOutcome! {
        if (idx := _.findRecordIndex(resource)) {
            const curEtag = _.records.items[idx].policy.etag;
            if (newPolicy.etag.len > 0 && curEtag.len > 0 && !std.mem.eql(u8, newPolicy.etag, curEtag)) {
                return SetPolicyOutcome{
                    status: Status.ABORTED,
                    newEtag: curEtag,
                    errorMessage: "ETag mismatch during concurrent SetIamPolicy",
                };
            }
            _.records.items[idx].policy.deinit(alloc);
            _.records.items[idx].policy = newPolicy;
            _.records.items[idx].revision += 1;
            return SetPolicyOutcome{
                status: Status.OK,
                newEtag: newPolicy.etag,
            };
        }
        try _.records.append(alloc, ResourcePolicyRecord{
            resource: resource,
            policy: newPolicy,
            revision: 1,
        });
        return SetPolicyOutcome{
            status: Status.OK,
            newEtag: newPolicy.etag,
        };
    }

    /// `TestIamPermissions(resource, member, requestedPermissions)` — returns subset of granted permissions.
    pub fn testIamPermissions(
        alloc: std.mem.Allocator,
        resource: string,
        member: string,
        requested: []const string,
    ): std.ArrayListUnmanaged(string)! {
        let granted: std.ArrayListUnmanaged(string) = .empty;
        errdefer granted.deinit(alloc);

        const idx = _.findRecordIndex(resource) orelse return granted;
        const pol = _.records.items[idx].policy;

        let ri: usize = 0;
        while (ri < requested.len) {
            const perm = requested[ri];
            if (_.memberHasPermission(pol, member, perm)) {
                try granted.append(alloc, perm);
            }
            ri += 1;
        }
        return granted;
    }

    fn memberHasPermission(pol: IamPolicy, member: string, permission: string): bool {
        let bi: usize = 0;
        while (bi < pol.bindings.items.len) {
            const b = pol.bindings.items[bi];
            if (b.hasMember(member) || b.hasMember("allUsers") || b.hasMember("allAuthenticatedUsers")) {
                let pi: usize = 0;
                while (pi < _.rolePerms.items.len) {
                    if (std.mem.eql(u8, _.rolePerms.items[pi].role, b.role) &&
                        std.mem.eql(u8, _.rolePerms.items[pi].permission, permission)) {
                        return true;
                    }
                    pi += 1;
                }
            }
            bi += 1;
        }
        return false;
    }

    /// Validate member principal syntax (`user:`, `serviceAccount:`, `group:`, `domain:`, `allUsers`).
    pub static fn isValidPrincipal(member: string): bool {
        if (std.mem.eql(u8, member, "allUsers") || std.mem.eql(u8, member, "allAuthenticatedUsers")) return true;
        if (std.mem.startsWith(u8, member, "user:")) return member.len > 5;
        if (std.mem.startsWith(u8, member, "serviceAccount:")) return member.len > 15;
        if (std.mem.startsWith(u8, member, "group:")) return member.len > 6;
        if (std.mem.startsWith(u8, member, "domain:")) return member.len > 7;
        if (std.mem.startsWith(u8, member, "principal:")) return member.len > 10;
        if (std.mem.startsWith(u8, member, "principalSet:")) return member.len > 13;
        return false;
    }
}

/// Summary diff between two `IamPolicy` snapshots.
pub struct PolicyDiffSummary {
    pub addedRoles: usize = 0;
    pub removedRoles: usize = 0;
    pub versionChanged: bool = false;
}

/// Compute high-level role binding diff between `oldPol` and `newPol`.
pub fn diffIamPolicies(oldPol: IamPolicy, newPol: IamPolicy): PolicyDiffSummary {
    let diff = PolicyDiffSummary{
        versionChanged: oldPol.version != newPol.version,
    };
    let i: usize = 0;
    while (i < newPol.bindings.items.len) {
        let found = false;
        let j: usize = 0;
        while (j < oldPol.bindings.items.len) {
            if (std.mem.eql(u8, newPol.bindings.items[i].role, oldPol.bindings.items[j].role)) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) diff.addedRoles += 1;
        i += 1;
    }
    i = 0;
    while (i < oldPol.bindings.items.len) {
        let found = false;
        let j: usize = 0;
        while (j < newPol.bindings.items.len) {
            if (std.mem.eql(u8, oldPol.bindings.items[i].role, newPol.bindings.items[j].role)) {
                found = true;
                break;
            }
            j += 1;
        }
        if (!found) diff.removedRoles += 1;
        i += 1;
    }
    return diff;
}
