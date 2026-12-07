[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# github-from-package

> 版本：`0.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

return the github url from a package.json file

## 安装与导入

```bash
cap add github-from-package
```

```cp
import { isWordChar } from "github-from-package";
```

## 核心导出 API

- `export fn isWordChar(ch: u8): bool;`
- `export fn matchGithubUrl(alloc: std.mem.Allocator, str: &[]u8): !([]u8)?;`
- `export fn githubFromPackage(alloc: std.mem.Allocator, pkg: PackageInfo): !([]u8)?;`
- `export fn githubFromJson(alloc: std.mem.Allocator, package_json: &[]u8): !([]u8)?;`
