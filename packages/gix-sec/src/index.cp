// Source: crates.io/gix-sec@0.17.0 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 474 -> CP LOC: 504 (106.3%)
// A shared security and trust model for gitoxide crates (Trust, Permission, ReadWrite, Access, ReadOnly, Identity).

export {
    Trust,
    TrustResult,
    TrustMap,
} from "./trust.cp";

export {
    Permission,
    PermissionError,
    PermissionCheckStr,
    PermissionCheck,
    ReadWrite,
    ReadOnly,
    Access,
} from "./permission.cp";

export {
    CredentialKind,
    Credentials,
    OwnershipError,
    OwnershipResult,
    OwnershipUidResult,
    sudoUidFromEnv,
    currentProcessUid,
    ownerUidFromPath,
    isPathOwnedByCurrentUser,
} from "./identity.cp";
