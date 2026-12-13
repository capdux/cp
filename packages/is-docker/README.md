[English](./README.md) | [简体中文](./README.zh-CN.md) | [AI Agent Quickref](./README_AGENT.md)

# is-docker

> Version: `0.2.0` | License: `MIT` | Type Declarations: [src/index.d.cp](./src/index.d.cp)

Check if the process is running inside a Docker container

## Install & Import

```bash
cap add is-docker
```

```cp
import { hasDockerEnvFile } from "is-docker";
```

## Core Exported API

- `export fn hasDockerEnvFile(): bool;`
- `export fn hasDockerInCgroup(): bool;`
- `export fn isDockerFrom(has_env_file: bool, cgroup_contents: &[]u8): bool;`
- `export fn isDocker(): bool;`
