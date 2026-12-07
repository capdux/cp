pub const DEFAULT_ENCODING: []const u8 = "utf8";
pub const DEFAULT_FILE_MODE: u32 = 0o666;
pub const DEFAULT_FOLDER_MODE: u32 = 0o777;
pub const DEFAULT_USER_UID: i32 = -1;
pub const DEFAULT_USER_GID: i32 = -1;
pub const DEFAULT_INTERVAL_ASYNC: u64 = 200;
pub const DEFAULT_TIMEOUT_ASYNC: u64 = 7500;
pub const DEFAULT_TIMEOUT_SYNC: u64 = 1000;
pub const IS_POSIX: bool = true;
pub const IS_USER_ROOT: bool = false;
pub const LIMIT_BASENAME_LENGTH: usize = 128;

pub struct ChownOptions {
    pub uid: i32 = -1,
    pub gid: i32 = -1,
}

pub struct ReadOptions {
    pub encoding: ([]const u8)? = null,
    pub timeout: u64 = DEFAULT_TIMEOUT_SYNC,
}

pub type TmpCreatedFn = fn([]const u8): void;

pub struct WriteOptions {
    pub encoding: []const u8 = DEFAULT_ENCODING,
    pub mode: u32? = null,
    pub chown: ChownOptions? = null,
    pub fsync: bool = true,
    pub fsyncWait: bool = true,
    pub tmpPurge: bool = true,
    pub timeout: u64 = DEFAULT_TIMEOUT_SYNC,
    pub tmpCreated: TmpCreatedFn? = null,
}
