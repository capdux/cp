[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# borrow-or-share

> 版本：`0.2.4` | 许可证：`MIT-0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

CP 官方生态包 borrow-or-share

## 安装与导入

```bash
cap add borrow-or-share
```

```cp
import { Ref } from "borrow-or-share";
```

## 核心导出 API

- `export enum BorrowMode`
- `export fn Ref(comptime T: type): type;`
- `export fn CowSlice(comptime T: type): type;`
- `export fn BoxedSlice(comptime T: type): type;`
- `export fn RcSlice(comptime T: type): type;`
- `export fn ArcSlice(comptime T: type): type;`
- `export fn bos(comptime T: type, value: auto): Ref(T);`
- `export fn borrowOrShare(comptime T: type, value: auto): &[]T;`
- `export fn borrowOrShareStr(value: auto): &[]u8;`
- `export fn Text(comptime T: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`borrow-or-share@0.2.4`)，许可证：MIT-0
