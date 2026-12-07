[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# parse-passwd

> 版本：`1.0.0` | 许可证：`MIT` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Parse a passwd file into a list of user objects

## 安装与导入

```bash
cap add parse-passwd
```

```cp
import { parseUserLine } from "parse-passwd";
```

## 核心导出 API

- `export fn parseUserLine(line: &[]u8): PasswdEntry?;`
- `export fn parsePasswd(alloc: std.mem.Allocator, content: &[]u8): ![]PasswdEntry;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`npm` (`parse-passwd@1.0.0`)，许可证：MIT
