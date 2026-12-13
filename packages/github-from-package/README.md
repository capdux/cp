[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# github-from-package

> Version: `0.0.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

return the github url from a package.json file

## Install & Import

```bash
cap add github-from-package
```

```cp
import { isWordChar } from "github-from-package";
```

## Core Exported API

- `export class RepositoryField`
- `export class PackageInfo`
- `export fn isWordChar(ch: u8): bool;`
- `export fn matchGithubUrl(alloc: std.mem.Allocator, str: &[]u8): !([]u8)?;`
- `export fn githubFromPackage(alloc: std.mem.Allocator, pkg: PackageInfo): !([]u8)?;`
- `export fn githubFromJson(alloc: std.mem.Allocator, package_json: &[]u8): !([]u8)?;`
