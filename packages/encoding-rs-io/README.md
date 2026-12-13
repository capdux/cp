[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# encoding-rs-io

> Version: `0.1.8` | License: `MIT OR Apache-2.0` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Streaming transcoding to UTF-8 with BOM sniffing and replacement handling (1:1 port of crates.io/encoding_rs_io)

## Install & Import

```bash
cap add encoding-rs-io
```

```cp
import { DecodeReaderBytes } from "encoding-rs-io";
```

## Core Exported API

- `export class DecodeReaderBytesBuilder`
- `export fn DecodeReaderBytes(comptime R: type): type;`

<!-- cap-source-attribution -->
## Upstream Source & License

- **Upstream**: `crates.io` (`encoding_rs_io@0.1.8`) (https://github.com/BurntSushi/encoding_rs_io), License: MIT OR Apache-2.0
