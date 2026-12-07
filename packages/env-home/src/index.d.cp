// Type definitions for CP

export enum Platform {
    Unix,
    Windows,
    Other
}

export fn readEnvNonEmpty(key: [*:0]&u8!): (&[]u8)?;
export fn nonEmpty(opt: (&[]u8)?): (&[]u8)?;
export fn envHomeDirWith(platform: Platform, home_val: (&[]u8)?, userprofile_val: (&[]u8)?): (&[]u8)?;
export fn envHomeDir(): (&[]u8)?;
