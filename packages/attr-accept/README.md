[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# attr-accept

> Version: `4.0.1` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

JavaScript implementation of HTML5 input accept attribute

## Install & Import

```bash
cap add attr-accept
```

```cp
import { baseMime } from "attr-accept";
```

## Core Exported API

- `export class FileWithType`
- `export fn baseMime(mime: string): string;`
- `export fn matchType(file_name: string, mime_type: string, base_mime: string, raw_type: string): bool;`
- `export fn accept(file: FileWithType?, accepted_files: string?): bool;`
- `export fn acceptList(file: FileWithType?, accepted_files: &[]string): bool;`
