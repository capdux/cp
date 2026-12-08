[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# node-gyp

> 版本：`13.1.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Node.js native addon build tool (configure, build, install, Python/VS toolchain discovery, config.gypi) in pure CP

## 安装与导入

```bash
cap add node-gyp
```

```cp
import { resolveCommand } from "node-gyp";
```

## 核心导出 API

- `export enum GypCommand`
- `export fn resolveCommand(name: string): GypCommand;`
- `export fn commandName(cmd: GypCommand): string;`
- `export fn parseFlagValue(arg: string, prefix: string): string?;`
- `export fn formatErrorMessage(alloc: std.mem.Allocator, errName: string, detail: string): ![]u8;`
- `export fn formatIssueMessage(alloc: std.mem.Allocator, nodeVersion: string, osName: string): ![]u8;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`node-gyp@13.1.0`)，许可证：MIT
