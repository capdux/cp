// Error types and diagnostics for bare-url (npm/bare-url@2.7.0)

pub const URLErrorCode = enum {
    INVALID_URL,
    INVALID_URL_SCHEME,
    INVALID_FILE_URL_HOST,
    INVALID_FILE_URL_PATH,
    INVALID_ARG_VALUE,
};

pub const BareUrlError = error{
    InvalidUrl,
    InvalidUrlScheme,
    InvalidFileUrlHost,
    InvalidFileUrlPath,
    InvalidArgValue,
    OutOfMemory,
};

pub struct URLErrorInfo {
    pub name: []const u8 = "URLError",
    pub code: URLErrorCode,
    pub msg: []const u8,
    pub input: ([]const u8)? = null,

    pub static fn invalidUrl(msg: []const u8, input: ([]const u8)?): URLErrorInfo {
        return URLErrorInfo {
            name: "URLError",
            code: .INVALID_URL,
            msg: msg,
            input: input,
        };
    }

    pub static fn invalidUrlScheme(msg: []const u8): URLErrorInfo {
        return URLErrorInfo {
            name: "URLError",
            code: .INVALID_URL_SCHEME,
            msg: msg,
            input: null,
        };
    }

    pub static fn invalidFileUrlHost(msg: []const u8): URLErrorInfo {
        return URLErrorInfo {
            name: "URLError",
            code: .INVALID_FILE_URL_HOST,
            msg: msg,
            input: null,
        };
    }

    pub static fn invalidFileUrlPath(msg: []const u8): URLErrorInfo {
        return URLErrorInfo {
            name: "URLError",
            code: .INVALID_FILE_URL_PATH,
            msg: msg,
            input: null,
        };
    }

    pub static fn invalidArgValue(msg: []const u8): URLErrorInfo {
        return URLErrorInfo {
            name: "URLError",
            code: .INVALID_ARG_VALUE,
            msg: msg,
            input: null,
        };
    }
}
