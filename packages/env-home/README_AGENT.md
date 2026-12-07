# env-home@0.1.0 (Agent Quickref)

> Determine the current user home directory via environment variables — 1:1 port of crates.io/env_home | License: MIT OR Apache-2.0
> Import: `import { ... } from "env-home";` | Full types: `src/index.d.cp`

## Types & Constants
- `export enum Platform`

## Functions
- `export fn readEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;`
- `export fn nonEmpty(opt: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDirWith(platform: Platform, home_val: (&[]u8)?, userprofile_val: (&[]u8)?): (&[]u8)?;`
- `export fn envHomeDir(): (&[]u8)?;`
