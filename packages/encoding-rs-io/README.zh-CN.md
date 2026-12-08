[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI 智能体速查](./README_AGENT.md)

# encoding-rs-io

> 版本：`0.1.8` | 许可证：`MIT OR Apache-2.0` | 类型声明：[src/index.d.cp](./src/index.d.cp)

Streaming transcoding to UTF-8 with BOM sniffing and replacement handling (1:1 port of crates.io/encoding_rs_io)

## 安装与导入

```bash
cap add encoding-rs-io
```

```cp
import { DecodeReaderBytes } from "encoding-rs-io";
```

## 核心导出 API

- `export fn DecodeReaderBytes(comptime R: type): type;`

<!-- cap-source-attribution -->
## 上游来源与许可证说明

- **上游生态**：`crates.io` (`encoding_rs_io@0.1.8`)，许可证：MIT OR Apache-2.0
