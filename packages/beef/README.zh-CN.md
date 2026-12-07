[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# beef

> 版本：`0.5.2` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CP 官方生态包 beef

## 安装与导入

```bash
cap add beef
```

```cp
import { Cow } from "beef";
```

## 核心导出 API

- `export fn Cow(comptime T: type): type;`
- `export fn LeanCow(comptime T: type): type;`
- `export fn wideCowSize(): usize;`
- `export fn leanCowSize(): usize;`
- `export fn supportsLean(): bool;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`beef@0.5.2`)，许可证：MIT OR Apache-2.0
