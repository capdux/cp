// Source: crates.io/gix-command@0.12.2 (https://github.com/GitoxideLabs/gitoxide, MIT OR Apache-2.0) | Upstream LOC: 805 -> CP LOC: 852 (105.8%)
//
// Launch commands very similarly to `Command`, but with `git` specific capabilities
// and adjustments: POSIX shell word-splitting, shebang parsing, `"$@"` injection,
// shell quoting, and Git repository environment context propagation.

export {
    EnvEntry,
    Outcome,
    ParseError,
    parseErrorMessage,
    commandLine,
    arguments,
} from "./parse.cp";

export {
    ShebangData,
    parseShebang,
    isBareCommand,
    splitPaths,
    hasExtension,
    preventFurtherPathLookup,
    extractInterpreter,
} from "./shebang.cp";

export {
    Stdio,
    Context,
    CommandSpec,
    SHELL_SCRIPT_CHARS,
    NO_MANUAL_SPLIT_CHARS,
    Prepare,
} from "./prepare.cp";

import { Prepare, Stdio } from "./prepare.cp";

/// Prepare `cmd` for spawning by configuring it with builder methods.
///
/// Default IO is configured for typical API usage:
/// - `stdin` is `Stdio.Null` to prevent blocking unexpectedly
/// - `stdout` is `Stdio.Piped` for consumption by the caller
/// - `stderr` is `Stdio.Inherit` to allow diagnostics to reach the user
pub fn prepare(cmd: []const u8): Prepare {
    return Prepare{
        .command = cmd,
        .stdin_cfg = Stdio.Null,
        .stdout_cfg = Stdio.Piped,
        .stderr_cfg = Stdio.Inherit,
    };
}
