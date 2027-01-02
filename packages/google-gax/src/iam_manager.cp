// packages/google-gax/src/iam_manager.cp
// Full `google.iam.v1.IAMPolicy` service engine (`src/iamService.js`):
// GetIamPolicy, SetIamPolicy with ETag optimistic concurrency, TestIamPermissions, AuditConfig, and policy diffs.

const std = @import("std");
import { ManagedVec } from "cap:col";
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
    pub exemptedMembers: ManagedVec<string>? = null;

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        * = alloc;
        if (_.exemptedMembers != null) {
            const v = &_.exemptedMembers.?;
            v.deinit();
            _.exemptedMembers = null;
        }
    }

    pub fn isExempted(member: string): bool {
        if (_.exemptedMembers != null) {
            const slice = _.exemptedMembers.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i], member)) return true;
                i += 1;
            }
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
    pub records: ManagedVec<ResourcePolicyRecord>? = null;
    pub rolePerms: ManagedVec<RolePermissionDef>? = null;
    pub auditConfigs: ManagedVec<AuditLogConfig>? = null;

    pub static fn init(): IamPolicyManager {
        return IamPolicyManager{
            records: null,
            rolePerms: null,
            auditConfigs: null,
        };
    }

    pub fn deinit(*_, alloc: std.mem.Allocator) {
        if (_.records != null) {
            const v = &_.records.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.records = null;
        }
        if (_.rolePerms != null) {
            const v = &_.rolePerms.?;
            v.deinit();
            _.rolePerms = null;
        }
        if (_.auditConfigs != null) {
            const v = &_.auditConfigs.?;
            const slice = v.asMutSlice();
            let i: usize = 0;
            while (i < slice.len) {
                slice[i].deinit(alloc);
                i += 1;
            }
            v.deinit();
            _.auditConfigs = null;
        }
    }

    /// Define a permission granted by an IAM role (for `testIamPermissions`).
    pub fn defineRolePermission(*_, alloc: std.mem.Allocator, role: string, permission: string): void! {
        if (_.rolePerms == null) {
            _.rolePerms = ManagedVec<RolePermissionDef>.init(alloc);
        }
        const v = &_.rolePerms.?;
        try v.push(RolePermissionDef{ role: role, permission: permission });
    }

    /// Add an audit log configuration rule.
    pub fn addAuditConfig(*_, alloc: std.mem.Allocator, cfg: AuditLogConfig): void! {
        if (_.auditConfigs == null) {
            _.auditConfigs = ManagedVec<AuditLogConfig>.init(alloc);
        }
        const v = &_.auditConfigs.?;
        try v.push(cfg);
    }

    fn findRecordIndex(resource: string): usize? {
        if (_.records != null) {
            const slice = _.records.?.asSlice();
            let i: usize = 0;
            while (i < slice.len) {
                if (std.mem.eql(u8, slice[i].resource, resource)) return i;
                i += 1;
            }
        }
        return null;
    }

    /// `GetIamPolicy(resource, requestedPolicyVersion)`.
    pub fn getIamPolicy(resource: string): IamPolicy? {
        if (idx := _.findRecordIndex(resource)) {
            return _.records.?.asSlice()[idx].policy;
        }
        return null;
    }

    /// `SetIamPolicy(resource, policy)` with ETag concurrency check.
    pub fn setIamPolicy(*_, alloc: std.mem.Allocator, resource: string, newPolicy: IamPolicy): SetPolicyOutcome! {
        if (idx := _.findRecordIndex(resource)) {
            const v = &_.records.?;
            const slice = v.asMutSlice();
            const curEtag = slice[idx].policy.etag;
            if (newPolicy.etag.len > 0 && curEtag.len > 0 && !std.mem.eql(u8, newPolicy.etag, curEtag)) {
                return SetPolicyOutcome{
                    status: Status.ABORTED,
                    newEtag: curEtag,
                    errorMessage: "ETag mismatch during concurrent SetIamPolicy",
                };
            }
            slice[idx].policy.deinit(alloc);
            slice[idx].policy = newPolicy;
            slice[idx].revision += 1;
            return SetPolicyOutcome{
                status: Status.OK,
                newEtag: newPolicy.etag,
            };
        }
        if (_.records == null) {
            _.records = ManagedVec<ResourcePolicyRecord>.init(alloc);
        }
        const v = &_.records.?;
        try v.push(ResourcePolicyRecord{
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
    ): ManagedVec<string>! {
        let granted = ManagedVec<string>.init(alloc);
        errdefer granted.deinit();

        const idx = _.findRecordIndex(resource) orelse return granted;
        const pol = _.records.?.asSlice()[idx].policy;

        let ri: usize = 0;
        while (ri < requested.len) {
            const perm = requested[ri];
            if (_.memberHasPermission(pol, member, perm)) {
                try granted.push(perm);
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
                if (_.rolePerms != null) {
                    const rpSlice = _.rolePerms.?.asSlice();
                    let pi: usize = 0;
                    while (pi < rpSlice.len) {
                        if (std.mem.eql(u8, rpSlice[pi].role, b.role) &&
                            std.mem.eql(u8, rpSlice[pi].permission, permission)) {
                            return true;
                        }
                        pi += 1;
                    }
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
