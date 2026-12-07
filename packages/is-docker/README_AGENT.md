# is-docker@0.2.0 (Agent Quickref)

> Check if the process is running inside a Docker container | License: MIT
> Import: `import { ... } from "is-docker";` | Full types: `src/index.d.cp`

## Functions
- `export fn hasDockerEnvFile(): bool;`
- `export fn hasDockerInCgroup(): bool;`
- `export fn isDockerFrom(has_env_file: bool, cgroup_contents: &[]u8): bool;`
- `export fn isDocker(): bool;`
