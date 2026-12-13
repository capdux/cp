// Type definitions for CP

export enum Trust {
    Reduced = 0,
    Full = 1
}

export class TrustResult {
    ok: bool,
    value: Trust,
    err_kind: OwnershipError,
    fn success(val: Trust): TrustResult;
    fn err(kind: OwnershipError): TrustResult;
    fn unwrapOr(fallback: Trust): Trust;
}

export class TrustMap {
    full: T,
    reduced: T,
    fn init(full_val: T, reduced_val: T): TrustMap<T>;
    fn byTrust(trust: Trust): T;
}

export enum Permission {
    Forbid = 0,
    Deny = 1,
    Allow = 2
}

export class PermissionError {
    resource: R,
    fn init(resource: R): PermissionError<R>;
    fn formatMessage(buf: []u8): &[]u8;
}

export class PermissionCheckStr {
    allowed: bool,
    forbidden: bool,
    resource: (&[]u8)?,
    fn isOk(): bool;
    fn value(): (&[]u8)?;
}

export class PermissionCheck {
    allowed: bool,
    forbidden: bool,
    resource: R?,
    fn evaluate(perm: Permission, res: R): PermissionCheck<R>;
    fn isOk(): bool;
    fn isForbidden(): bool;
    fn value(): R?;
}

export class ReadWrite {
    bits: u8,
    fn fromBits(raw: u8): ReadWrite;
    fn isEmpty(): bool;
    fn isAll(): bool;
    fn canRead(): bool;
    fn canWrite(): bool;
    fn contains(other: ReadWrite): bool;
    fn intersects(other: ReadWrite): bool;
    fn unionWith(other: ReadWrite): ReadWrite;
    fn intersect(other: ReadWrite): ReadWrite;
    fn insert(_: auto, other: ReadWrite);
    fn remove(_: auto, other: ReadWrite);
    fn eql(other: ReadWrite): bool;
    fn toStr(): &[]u8;
}

export class ReadOnly {
    inner: T,
    fn init(val: T): ReadOnly<T>;
    fn get(): T;
}

export class Access {
    permission: Permission,
    mode: ReadWrite,
    fn readOnly(): Access;
    fn readWrite(): Access;
    fn denied(): Access;
    fn forbidden(): Access;
    fn allowsRead(): bool;
    fn allowsWrite(): bool;
}

export enum CredentialKind {
    UsernamePassword = 0,
    Encoded = 1
}

export class Credentials {
    kind: CredentialKind,
    primary: &[]u8,
    secret: &[]u8,
    oauth_refresh_token: (&[]u8)?,
    fn usernamePassword(user_name: &[]u8, pass_word: &[]u8, refresh_token: (&[]u8)?): Credentials;
    fn encoded(auth_type: &[]u8, cred: &[]u8, refresh_token: (&[]u8)?): Credentials;
    fn isUsernamePassword(): bool;
    fn isEncoded(): bool;
    fn username(): (&[]u8)?;
    fn password(): (&[]u8)?;
    fn authtype(): (&[]u8)?;
    fn credential(): (&[]u8)?;
    fn eql(other: Credentials): bool;
}

export enum OwnershipError {
    None = 0,
    NotFound = 1,
    PermissionDenied = 2,
    PathTooLong = 3,
    SystemError = 4
}

export class OwnershipResult {
    ok: bool,
    owned: bool,
    err_kind: OwnershipError,
    fn success(owned: bool): OwnershipResult;
    fn err(kind: OwnershipError): OwnershipResult;
}

export fn sudoUidFromEnv(): u32?;
export fn currentProcessUid(): u32;
export fn ownerUidFromPath(path: &[]u8): OwnershipUidResult;
export class OwnershipUidResult {
    ok: bool,
    uid: u32,
    err_kind: OwnershipError,
}

export fn isPathOwnedByCurrentUser(path: &[]u8): OwnershipResult;
