// Type definitions for CP

export fn isWordChar(ch: u8): bool;
export class RepositoryField {
    repo_type: (&[]u8)?,
    url: (&[]u8)?,
}

export class PackageInfo {
    name: (&[]u8)?,
    version: (&[]u8)?,
    repository_str: (&[]u8)?,
    repository: RepositoryField?,
    homepage: (&[]u8)?,
    bugs_url: (&[]u8)?,
    raw_json: (&[]u8)?,
}

export fn matchGithubUrl(alloc: std.mem.Allocator, str: &[]u8): !([]u8)?;
export fn githubFromPackage(alloc: std.mem.Allocator, pkg: PackageInfo): !([]u8)?;
export fn githubFromJson(alloc: std.mem.Allocator, package_json: &[]u8): !([]u8)?;
