[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# giget

> 版本：`3.3.1` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Download templates and git repositories with pleasure (CP port of unjs/giget)

## 安装与导入

```bash
cap add giget
```

```cp
import { isProtoChar } from "giget";
```

## 核心导出 API

- `export fn isProtoChar(c: u8): bool;`
- `export fn resolveProviderSource(allocator: std.mem.Allocator, input: &[]u8, default_provider: &[]u8): !ResolvedSource;`
- `export fn cacheDirectory(allocator: std.mem.Allocator, xdg_cache_home: (&[]u8)?, home_dir: (&[]u8)?): ![]u8;`
- `export fn currentShell(env_shell: (&[]u8)?, is_windows: bool): &[]u8;`
- `export fn globMatch(pattern: &[]u8, text: &[]u8): bool;`
- `export fn matchesIgnorePatterns(path: &[]u8, patterns: &[]&[]u8): bool;`
- `export fn rewriteArchiveEntryPath(allocator: std.mem.Allocator, entry_path: &[]u8, subdir: &[]u8, ignore: &[]&[]u8): !([]u8)?;`
- `export fn resolveTemplate(allocator: std.mem.Allocator, input: &[]u8, options: DownloadOptions): !DownloadResult;`
- `export fn parseCliArgs(allocator: std.mem.Allocator, argv: &[]&[]u8): !CliArgs;`
