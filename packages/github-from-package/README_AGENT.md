# github-from-package@0.0.0 (Agent Quickref)

> return the github url from a package.json file | License: MIT
> Import: `import { ... } from "github-from-package";` | Full types: `src/index.d.cp`

## Functions
- `export fn isWordChar(ch: u8): bool;`
- `export fn matchGithubUrl(alloc: std.mem.Allocator, str: &[]u8): !([]u8)?;`
- `export fn githubFromPackage(alloc: std.mem.Allocator, pkg: PackageInfo): !([]u8)?;`
- `export fn githubFromJson(alloc: std.mem.Allocator, package_json: &[]u8): !([]u8)?;`
