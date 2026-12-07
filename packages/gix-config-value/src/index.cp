// Source: crates.io/gix-config-value@0.21.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 1107 -> CP LOC: 1310 (118.3%)
// Git-config value parsers: Boolean, Integer (with k/m/g suffixes), Color (names/ANSI/RGB/attributes), and Path interpolation.

export {
    ErrorKind,
    ConfigValueError,
} from "./error.cp";

export {
    INT_ERR_MSG,
    INT_OVERFLOW_MSG,
    INT_OUT_OF_RANGE_MSG,
    Suffix,
    IntegerResult,
    I64Result,
    U64Result,
    I32Result,
    U32Result,
    UsizeResult,
    IsizeResult,
    parseLikeGit,
    Integer,
} from "./integer.cp";

export {
    BOOL_ERR_MSG,
    BooleanResult,
    parseTrue,
    parseFalse,
    Boolean,
} from "./boolean.cp";

export {
    COLOR_ERR_MSG,
    Rgb,
    ColorNameKind,
    ColorName,
    ColorNameResult,
    parseHexColor,
    ATTR_BOLD,
    ATTR_DIM,
    ATTR_ITALIC,
    ATTR_UL,
    ATTR_BLINK,
    ATTR_REVERSE,
    ATTR_STRIKE,
    ATTR_RESET,
    ATTR_NO_DIM,
    ATTR_NO_BOLD,
    ATTR_NO_ITALIC,
    ATTR_NO_UL,
    ATTR_NO_BLINK,
    ATTR_NO_REVERSE,
    ATTR_NO_STRIKE,
    ATTR_ALL_MASK,
    Attribute,
    AttributeResult,
    ColorResult,
    Color,
} from "./color.cp";

export {
    OPTIONAL_PREFIX,
    GIT_INSTALL_PREFIX,
    HomeForUserFn,
    InterpolateContext,
    homeForUser,
    PathInterpolateResult,
    Path,
} from "./path.cp";
