// Origin: Ported from _ref/blood/pkg/ui/terminal/shell_hooks.blood (MIT, anomalyco/blood, commit 302a713fa5f2)
// Opt-in, idempotent shell integration scripts (Zsh, Bash, Fish, PowerShell, Cmd) plus
// OSC-133 semantic prompt tracking (A/B/C/D exit codes), OSC-7 / OSC-9;9 CWD tracking,
// OSC-0/1/2 title stack, and semantic command-block navigation.

import std from "std";
import { ManagedVec, OwnedBytes, RaiiColError } from "cap:col";

// ============================================================================
// Shell Integration Scripts (Zsh, Bash, Fish, PowerShell, Cmd)
// ============================================================================

/// Target interactive shell for `shellIntegrationScript`.
pub enum ShellKind: u8 {
    Zsh = 0,
    Bash = 1,
    Fish = 2,
    PowerShell = 3,
    Cmd = 4,

    fn name(): string {
        switch (_) {
            .Zsh => return "zsh",
            .Bash => return "bash",
            .Fish => return "fish",
            .PowerShell => return "pwsh",
            .Cmd => return "cmd",
        }
    }

    static fn fromProgramPath(path: []const u8): ShellKind? {
        if (path.len == 0) return null;
        let base_start: usize = path.len;
        while (base_start > 0) {
            const b = path[base_start - 1];
            if (b == 47 || b == 92) break;
            base_start -= 1;
        }
        const base = path[base_start..];
        if (asciiCaseEql(base, "zsh") || asciiCaseEql(base, "zsh.exe")) return ShellKind.Zsh;
        if (asciiCaseEql(base, "bash") || asciiCaseEql(base, "bash.exe")) return ShellKind.Bash;
        if (asciiCaseEql(base, "fish") || asciiCaseEql(base, "fish.exe")) return ShellKind.Fish;
        if (asciiCaseEql(base, "pwsh") || asciiCaseEql(base, "pwsh.exe")
            || asciiCaseEql(base, "powershell") || asciiCaseEql(base, "powershell.exe")) {
            return ShellKind.PowerShell;
        }
        if (asciiCaseEql(base, "cmd") || asciiCaseEql(base, "cmd.exe")) return ShellKind.Cmd;
        return null;
    }
}

fn asciiLowerByte(b: u8): u8 {
    return if (b >= 65 && b <= 90) (b + 32) else b;
}

fn asciiCaseEql(a: []const u8, b: []const u8): bool {
    if (a.len != b.len) return false;
    let i: usize = 0;
    while (i < a.len) : (i += 1) {
        if (asciiLowerByte(a[i]) != asciiLowerByte(b[i])) return false;
    }
    return true;
}

const ZSH_SCRIPT: string =
    "# CapCode terminal shell integration (Zsh)\n"
    ++ "[[ -n \"${__CAP_TERM_INTEGRATION:-}\" ]] && return 0\n"
    ++ "__CAP_TERM_INTEGRATION=1\n"
    ++ "__cap_term_cmd_ran=0\n\n"
    ++ "__cap_term_urlencode() {\n"
    ++ "    emulate -L zsh\n"
    ++ "    setopt no_multibyte\n"
    ++ "    local s=\"$1\" i=1 len=${#1} ch hex out=\"\"\n"
    ++ "    while (( i <= len )); do\n"
    ++ "        ch=\"${s[$i]}\"\n"
    ++ "        case \"$ch\" in\n"
    ++ "            [a-zA-Z0-9./_~:-]) out+=\"$ch\" ;;\n"
    ++ "            *) printf -v hex '%%%02X' \"'$ch\"; out+=\"$hex\" ;;\n"
    ++ "        esac\n"
    ++ "        (( i++ ))\n"
    ++ "    done\n"
    ++ "    printf '%s' \"$out\"\n"
    ++ "}\n\n"
    ++ "__cap_term_precmd() {\n"
    ++ "    local bt_status=$?\n"
    ++ "    if (( __cap_term_cmd_ran )); then\n"
    ++ "        printf '\\033]133;D;%d\\007' \"$bt_status\"\n"
    ++ "        __cap_term_cmd_ran=0\n"
    ++ "    fi\n"
    ++ "    local bt_host=\"${HOST:-localhost}\"\n"
    ++ "    local bt_pwd\n"
    ++ "    bt_pwd=\"$(__cap_term_urlencode \"$PWD\")\"\n"
    ++ "    printf '\\033]7;file://%s%s\\007' \"$bt_host\" \"$bt_pwd\"\n"
    ++ "    printf '\\033]133;A\\007'\n"
    ++ "    case \"$PROMPT\" in\n"
    ++ "        *'133;B'*) ;;\n"
    ++ "        *) PROMPT=\"${PROMPT}%{\"$'\\033]133;B\\007'\"%}\" ;;\n"
    ++ "    esac\n"
    ++ "}\n\n"
    ++ "__cap_term_preexec() {\n"
    ++ "    __cap_term_cmd_ran=1\n"
    ++ "    printf '\\033]133;C\\007'\n"
    ++ "}\n\n"
    ++ "autoload -Uz add-zsh-hook\n"
    ++ "add-zsh-hook precmd __cap_term_precmd\n"
    ++ "add-zsh-hook preexec __cap_term_preexec\n";

const BASH_SCRIPT: string =
    "# CapCode terminal shell integration (Bash)\n"
    ++ "[ -n \"${__CAP_TERM_INTEGRATION:-}\" ] && return 0\n"
    ++ "__CAP_TERM_INTEGRATION=1\n"
    ++ "__cap_term_in_cmd=0\n"
    ++ "__cap_term_ready=0\n"
    ++ "__cap_term_in_preexec=0\n"
    ++ "__cap_term_prev_debug=\"\"\n\n"
    ++ "__cap_term_ret() {\n"
    ++ "    return \"$1\"\n"
    ++ "}\n\n"
    ++ "__cap_term_urlencode() {\n"
    ++ "    local LC_ALL=C\n"
    ++ "    local s=\"$1\" len i __bt_c __bt_b __bt_hex out=\"\"\n"
    ++ "    len=${#s}\n"
    ++ "    for (( i = 0; i < len; i++ )); do\n"
    ++ "        __bt_c=\"${s:i:1}\"\n"
    ++ "        case \"$__bt_c\" in\n"
    ++ "            [a-zA-Z0-9./_~:-]) out+=\"$__bt_c\" ;;\n"
    ++ "            *)\n"
    ++ "                printf -v __bt_b '%d' \"'$__bt_c\"\n"
    ++ "                if (( __bt_b < 0 )); then __bt_b=$(( __bt_b + 256 )); fi\n"
    ++ "                printf -v __bt_hex '%%%02X' \"$__bt_b\"\n"
    ++ "                out+=\"$__bt_hex\"\n"
    ++ "                ;;\n"
    ++ "        esac\n"
    ++ "    done\n"
    ++ "    printf '%s' \"$out\"\n"
    ++ "}\n\n"
    ++ "__cap_term_precmd() {\n"
    ++ "    local __bt_st=$?\n"
    ++ "    __cap_term_in_preexec=1\n"
    ++ "    unset __bt_ps\n"
    ++ "    __cap_term_ready=0\n"
    ++ "    if [ \"${__cap_term_in_cmd:-0}\" -eq 1 ]; then\n"
    ++ "        printf '\\033]133;D;%d\\007' \"$__bt_st\"\n"
    ++ "        __cap_term_in_cmd=0\n"
    ++ "    fi\n"
    ++ "    local bt_host=\"${HOSTNAME:-localhost}\"\n"
    ++ "    local bt_pwd\n"
    ++ "    bt_pwd=\"$(__cap_term_urlencode \"$PWD\")\"\n"
    ++ "    printf '\\033]7;file://%s%s\\007' \"$bt_host\" \"$bt_pwd\"\n"
    ++ "    printf '\\033]133;A\\007'\n"
    ++ "    case \"${PS1:-}\" in\n"
    ++ "        *'133;B'*) ;;\n"
    ++ "        *) PS1=\"${PS1:-}\\[\\033]133;B\\007\\]\" ;;\n"
    ++ "    esac\n"
    ++ "    __cap_term_in_preexec=0\n"
    ++ "    return \"$__bt_st\"\n"
    ++ "}\n\n"
    ++ "__cap_term_arm() {\n"
    ++ "    local __bt_st=$?\n"
    ++ "    __cap_term_in_preexec=1\n"
    ++ "    __cap_term_ready=1\n"
    ++ "    __cap_term_in_preexec=0\n"
    ++ "    return \"$__bt_st\"\n"
    ++ "}\n\n"
    ++ "__cap_term_record_prev() {\n"
    ++ "    local __bt_raw=\"$1\"\n"
    ++ "    local __bt_cur=\"\"\n"
    ++ "    __cap_term_in_preexec=1\n"
    ++ "    if [ -n \"$__bt_raw\" ]; then\n"
    ++ "        __bt_extract_trap() {\n"
    ++ "            if [ \"${1:-}\" = \"--\" ]; then __bt_cur=\"${2:-}\"; else __bt_cur=\"${1:-}\"; fi\n"
    ++ "        }\n"
    ++ "        eval \"__bt_extract_trap ${__bt_raw#trap }\"\n"
    ++ "        unset -f __bt_extract_trap\n"
    ++ "    fi\n"
    ++ "    case \"$__bt_cur\" in\n"
    ++ "        __cap_term_preexec) __cap_term_need_trap=0 ;;\n"
    ++ "        \"\") __cap_term_prev_debug=\"\"; __cap_term_need_trap=1 ;;\n"
    ++ "        *) __cap_term_prev_debug=\"$__bt_cur\"; __cap_term_need_trap=1 ;;\n"
    ++ "    esac\n"
    ++ "    __cap_term_in_preexec=0\n"
    ++ "}\n\n"
    ++ "__cap_term_run_prev() {\n"
    ++ "    local __bt_r=\"$1\"\n"
    ++ "    __cap_term_ret \"$__bt_r\"\n"
    ++ "    eval -- \"$__cap_term_prev_debug\"\n"
    ++ "}\n\n"
    ++ "__cap_term_preexec() {\n"
    ++ "    local __bt_st=$?\n"
    ++ "    local __bt_rc=0\n"
    ++ "    if [ \"${__cap_term_in_preexec:-0}\" -eq 1 ]; then return 0; fi\n"
    ++ "    case \"${BASH_COMMAND:-}\" in\n"
    ++ "        __cap_term_precmd|__cap_term_precmd\\ *|__cap_term_arm|__cap_term_arm\\ *) return 0 ;;\n"
    ++ "    esac\n"
    ++ "    __cap_term_in_preexec=1\n"
    ++ "    if [ -n \"${__cap_term_prev_debug:-}\" ]; then\n"
    ++ "        __cap_term_run_prev \"$__bt_st\"\n"
    ++ "        __bt_rc=$?\n"
    ++ "    fi\n"
    ++ "    if [ \"${__cap_term_ready:-0}\" -eq 1 ] && [ \"${__cap_term_in_cmd:-0}\" -eq 0 ]; then\n"
    ++ "        __cap_term_ready=0\n"
    ++ "        __cap_term_in_cmd=1\n"
    ++ "        printf '\\033]133;C\\007'\n"
    ++ "    fi\n"
    ++ "    __cap_term_in_preexec=0\n"
    ++ "    return \"$__bt_rc\"\n"
    ++ "}\n\n"
    ++ "__cap_term_trap_sync=1\n"
    ++ "__bt_pre_cmd='__bt_ps=$?; if [ \"${__cap_term_trap_sync:-0}\" -eq 1 ]; then __cap_term_trap_sync=0; __bt_rt=\"$(trap -p DEBUG)\"; __cap_term_record_prev \"$__bt_rt\"; unset __bt_rt; if [ \"${__cap_term_need_trap:-0}\" -eq 1 ]; then trap '\\''__cap_term_preexec'\\'' DEBUG; fi; unset __cap_term_need_trap; fi; __cap_term_ret \"$__bt_ps\"; __cap_term_precmd'\n"
    ++ "if [[ \"$(declare -p PROMPT_COMMAND 2>/dev/null)\" == \"declare -a\"* ]]; then\n"
    ++ "    case \" ${PROMPT_COMMAND[*]} \" in\n"
    ++ "        *\" __cap_term_precmd \"*) ;;\n"
    ++ "        *) PROMPT_COMMAND=(\"$__bt_pre_cmd\" \"${PROMPT_COMMAND[@]}\" __cap_term_arm) ;;\n"
    ++ "    esac\n"
    ++ "else\n"
    ++ "    case \"${PROMPT_COMMAND:-}\" in\n"
    ++ "        *__cap_term_precmd*) ;;\n"
    ++ "        \"\") PROMPT_COMMAND=\"$__bt_pre_cmd\"$'\\n'\"__cap_term_arm\" ;;\n"
    ++ "        *) PROMPT_COMMAND=\"$__bt_pre_cmd\"$'\\n'\"${PROMPT_COMMAND}\"$'\\n'\"__cap_term_arm\" ;;\n"
    ++ "    esac\n"
    ++ "fi\n"
    ++ "unset __bt_pre_cmd\n";

const FISH_SCRIPT: string =
    "# CapCode terminal shell integration (Fish)\n"
    ++ "if set -q __CAP_TERM_INTEGRATION\n"
    ++ "    return 0\n"
    ++ "end\n"
    ++ "set -g __CAP_TERM_INTEGRATION 1\n\n"
    ++ "function __cap_term_emit_cwd --on-variable PWD\n"
    ++ "    set -l bt_pwd (string replace -a '%2F' '/' -- (string escape --style=url -- \"$PWD\"))\n"
    ++ "    printf '\\033]7;file://%s%s\\007' \"$hostname\" \"$bt_pwd\"\n"
    ++ "end\n\n"
    ++ "function __cap_term_preexec --on-event fish_preexec\n"
    ++ "    printf '\\033]133;C\\007'\n"
    ++ "end\n\n"
    ++ "function __cap_term_postexec --on-event fish_postexec\n"
    ++ "    set -l bt_status $status\n"
    ++ "    printf '\\033]133;D;%d\\007' \"$bt_status\"\n"
    ++ "end\n\n"
    ++ "function __cap_term_restore_status\n"
    ++ "    return $argv[1]\n"
    ++ "end\n\n"
    ++ "if functions -q fish_prompt; and not functions -q __cap_term_orig_fish_prompt\n"
    ++ "    functions -c fish_prompt __cap_term_orig_fish_prompt\n"
    ++ "    function fish_prompt\n"
    ++ "        set -l bt_status $status\n"
    ++ "        __cap_term_emit_cwd\n"
    ++ "        printf '\\033]133;A\\007'\n"
    ++ "        __cap_term_restore_status $bt_status\n"
    ++ "        __cap_term_orig_fish_prompt\n"
    ++ "        printf '\\033]133;B\\007'\n"
    ++ "    end\n"
    ++ "end\n";

const POWERSHELL_SCRIPT: string =
    "# CapCode terminal shell integration (PowerShell)\n"
    ++ "if ($script:__CAP_TERM_INTEGRATION) { return }\n"
    ++ "$script:__CAP_TERM_INTEGRATION = $true\n"
    ++ "$script:__cap_term_cmd_ran = $false\n"
    ++ "$script:__cap_term_esc = [char]27\n"
    ++ "$script:__cap_term_bel = [char]7\n"
    ++ "$script:__cap_term_prev_enter = $null\n"
    ++ "$script:__cap_term_prev_enter_fn = $null\n\n"
    ++ "if ((Test-Path function:global:prompt) -and -not (Test-Path function:global:__cap_term_orig_prompt)) {\n"
    ++ "    Copy-Item function:global:prompt function:global:__cap_term_orig_prompt\n"
    ++ "}\n\n"
    ++ "if (Get-Module -Name PSReadLine -ErrorAction SilentlyContinue) {\n"
    ++ "    $btPrevEnter = Get-PSReadLineKeyHandler -Key Enter -ErrorAction SilentlyContinue | Select-Object -First 1\n"
    ++ "    $btWrapEnter = $true\n"
    ++ "    if ($null -ne $btPrevEnter) {\n"
    ++ "        if ($null -ne $btPrevEnter.PSObject.Properties['ScriptBlock'] -and $null -ne $btPrevEnter.ScriptBlock) {\n"
    ++ "            $script:__cap_term_prev_enter = $btPrevEnter.ScriptBlock\n"
    ++ "        } elseif ([string]::IsNullOrEmpty($btPrevEnter.Function) -or $btPrevEnter.Function -eq 'AcceptLine') {\n"
    ++ "            $script:__cap_term_prev_enter_fn = 'AcceptLine'\n"
    ++ "        } elseif ($btPrevEnter.Function -eq 'ValidateAndAcceptLine') {\n"
    ++ "            $script:__cap_term_prev_enter_fn = 'ValidateAndAcceptLine'\n"
    ++ "        } else {\n"
    ++ "            $btWrapEnter = $false\n"
    ++ "        }\n"
    ++ "    }\n"
    ++ "    if ($btWrapEnter) {\n"
    ++ "        Set-PSReadLineKeyHandler -Key Enter -ScriptBlock {\n"
    ++ "            param($key, $arg)\n"
    ++ "            $script:__cap_term_cmd_ran = $true\n"
    ++ "            [Console]::Write(\"$($script:__cap_term_esc)]133;C$($script:__cap_term_bel)\")\n"
    ++ "            if ($null -ne $script:__cap_term_prev_enter) {\n"
    ++ "                & $script:__cap_term_prev_enter $key $arg\n"
    ++ "            } elseif ($script:__cap_term_prev_enter_fn -eq 'ValidateAndAcceptLine') {\n"
    ++ "                [Microsoft.PowerShell.PSConsoleReadLine]::ValidateAndAcceptLine($key, $arg)\n"
    ++ "            } else {\n"
    ++ "                [Microsoft.PowerShell.PSConsoleReadLine]::AcceptLine($key, $arg)\n"
    ++ "            }\n"
    ++ "        }\n"
    ++ "    }\n"
    ++ "}\n\n"
    ++ "function global:prompt {\n"
    ++ "    $btOk = $?\n"
    ++ "    $btCode = $LASTEXITCODE\n"
    ++ "    $btExit = if ($btOk) { 0 } elseif ($null -ne $btCode -and $btCode -ne 0) { $btCode } else { 1 }\n"
    ++ "    $esc = $script:__cap_term_esc\n"
    ++ "    $bel = $script:__cap_term_bel\n"
    ++ "    $out = \"\"\n"
    ++ "    if ($script:__cap_term_cmd_ran) {\n"
    ++ "        $out += \"${esc}]133;D;${btExit}${bel}\"\n"
    ++ "        $script:__cap_term_cmd_ran = $false\n"
    ++ "    }\n"
    ++ "    if ($PWD.Provider.Name -eq \"FileSystem\") {\n"
    ++ "        $btPath = $PWD.ProviderPath\n"
    ++ "        if ($btPath -notmatch '[\\x00-\\x1f\\x7f]') {\n"
    ++ "            $out += \"${esc}]9;9;${btPath}${bel}\"\n"
    ++ "        }\n"
    ++ "    }\n"
    ++ "    $out += \"${esc}]133;A${bel}\"\n"
    ++ "    if (Test-Path function:global:__cap_term_orig_prompt) {\n"
    ++ "        $global:LASTEXITCODE = $btCode\n"
    ++ "        $out += (& __cap_term_orig_prompt)\n"
    ++ "    } else {\n"
    ++ "        $out += \"PS $($PWD.ProviderPath)> \"\n"
    ++ "    }\n"
    ++ "    $out += \"${esc}]133;B${bel}\"\n"
    ++ "    $out\n"
    ++ "}\n";

const CMD_SCRIPT: string =
    "@rem CapCode terminal shell integration (cmd.exe)\n"
    ++ "@if defined __CAP_TERM_INTEGRATION goto :eof\n"
    ++ "@set \"__CAP_TERM_INTEGRATION=1\"\n"
    ++ "@if not defined PROMPT set \"PROMPT=$P$G\"\n"
    ++ "@rem cmd.exe has no native preexec hook or exit-code token, so emit 133;D, 9;9, 133;A, 133;B, 133;C.\n"
    ++ "@set \"PROMPT=$E]133;D$E\\$E]9;9;$P$E\\$E]133;A$E\\%PROMPT%$E]133;B$E\\$E]133;C$E\\\"\n";

/// Returns the opt-in, double-source-safe integration script for `shell`.
pub fn shellIntegrationScript(shell: ShellKind): string {
    switch (shell) {
        .Zsh => return ZSH_SCRIPT,
        .Bash => return BASH_SCRIPT,
        .Fish => return FISH_SCRIPT,
        .PowerShell => return POWERSHELL_SCRIPT,
        .Cmd => return CMD_SCRIPT,
    }
}

// ============================================================================
// OSC-133 Semantic Prompt Marks & Command Block History
// ============================================================================

/// Semantic prompt mark kind emitted via FinalTerm / iTerm2 `OSC 133;...`.
pub enum PromptMarkKind: u8 {
    None = 0,
    PromptStart = 1,   // OSC 133 ; A
    CommandStart = 2,  // OSC 133 ; B (end of prompt, start of command input)
    OutputStart = 3,   // OSC 133 ; C (command submitted, output begins)
    CommandEnd = 4,    // OSC 133 ; D [; exit_code]
}

/// Visual/semantic status of a tracked command block.
pub enum PromptStatus: u8 {
    Pending = 0,
    Running = 1,
    Ok = 2,
    Failed = 3,
}

fn optI32Eql(a: i32?, b: i32?): bool {
    if (va := a) {
        if (vb := b) return va == vb;
        return false;
    }
    return b == null;
}

/// Decoded `OSC 133` sequence payload.
pub struct Osc133Event {
    kind: PromptMarkKind = PromptMarkKind.None,
    exit_code: i32? = null,
    aid_offset: usize = 0,
    aid_len: usize = 0,
    cl_fresh_line: bool = false,

    fn eql(other: Osc133Event): bool {
        return _.kind == other.kind && optI32Eql(_.exit_code, other.exit_code)
            && _.cl_fresh_line == other.cl_fresh_line;
    }
}

/// Parses the body after `133;` from an `OSC 133` sequence:
/// - `A` (with optional `;aid=...` / `;k=i` / `;cl=line`)
/// - `B`
/// - `C`
/// - `D` or `D;<exit_code>` or `D;<exit_code>;aid=...`
pub fn parseOsc133Payload(payload: []const u8): Osc133Event? {
    if (payload.len == 0) return null;
    const tag = payload[0];
    if (payload.len > 1 && payload[1] != 59) return null;
    let ev = Osc133Event{};
    if (tag == 65) {
        ev.kind = PromptMarkKind.PromptStart;
    } else if (tag == 66) {
        ev.kind = PromptMarkKind.CommandStart;
    } else if (tag == 67) {
        ev.kind = PromptMarkKind.OutputStart;
    } else if (tag == 68) {
        ev.kind = PromptMarkKind.CommandEnd;
    } else {
        return null;
    }

    if (payload.len <= 2) return ev;
    const rest = payload[2..];
    let seg_idx: usize = 0;
    let pos: usize = 0;
    while (pos <= rest.len) {
        let seg_end = pos;
        while (seg_end < rest.len && rest[seg_end] != 59) : (seg_end += 1) {}
        const seg = rest[pos..seg_end];
        if (ev.kind == PromptMarkKind.CommandEnd && seg_idx == 0 && seg.len > 0) {
            if (code := parseSignedI32(seg)) {
                ev.exit_code = code;
            }
        } else if (seg.len >= 4 && seg[0] == 97 && seg[1] == 105 && seg[2] == 100 && seg[3] == 61) {
            ev.aid_offset = 2 + pos + 4;
            ev.aid_len = seg.len - 4;
        } else if (std.mem.eql(u8, seg, "cl=line") || std.mem.eql(u8, seg, "cl=m")) {
            ev.cl_fresh_line = true;
        }
        if (seg_end >= rest.len) break;
        pos = seg_end + 1;
        seg_idx += 1;
    }
    return ev;
}

fn parseSignedI32(s: []const u8): i32? {
    if (s.len == 0 || s.len > 11) return null;
    let i: usize = 0;
    let neg = false;
    if (s[0] == 45) {
        neg = true;
        i = 1;
    } else if (s[0] == 43) {
        i = 1;
    }
    if (i >= s.len) return null;
    let acc: i64 = 0;
    while (i < s.len) : (i += 1) {
        const b = s[i];
        if (b < 48 || b > 57) return null;
        acc = acc * 10 + ((b - 48) as i64);
        if (acc > 2_147_483_648) return null;
    }
    if (neg) {
        if (acc == 2_147_483_648) return -2147483648;
        return -(acc as i32);
    }
    if (acc > 2_147_483_647) return null;
    return acc as i32;
}

/// One semantic prompt/command block anchored by absolute row indices in the scrollback+screen.
pub struct PromptBlock {
    prompt_row: u64 = 0,
    prompt_col: u64 = 0,
    cmd_start_row: u64? = null,
    cmd_start_col: u64 = 0,
    output_start_row: u64? = null,
    end_row: u64? = null,
    exit_code: i32? = null,
    status: PromptStatus = PromptStatus.Pending,
    started_at_ns: u64 = 0,
    finished_at_ns: u64 = 0,
    cwd_offset: usize = 0,
    cwd_len: usize = 0,

    fn isComplete(): bool {
        return _.status == PromptStatus.Ok || _.status == PromptStatus.Failed;
    }

    fn containsRow(abs_row: u64): bool {
        if (abs_row < _.prompt_row) return false;
        if (er := _.end_row) {
            return abs_row <= er;
        }
        return true;
    }

    fn durationNs(): u64 {
        if (_.finished_at_ns >= _.started_at_ns && _.started_at_ns > 0) {
            return _.finished_at_ns - _.started_at_ns;
        }
        return 0;
    }
}

pub const MAX_COMMAND_BLOCKS: usize = 2048;

/// Tracks semantic OSC-133 prompt blocks, OSC-7/9;9 CWD history, and OSC-0/1/2 title stack.
pub struct CommandBlockHistory {
    blocks: ManagedVec<PromptBlock>,
    cwd_pool: OwnedBytes,
    current_cwd: OwnedBytes,
    current_title: OwnedBytes,
    current_icon_title: OwnedBytes,
    title_stack_data: OwnedBytes,
    title_stack_spans: ManagedVec<TitleSpan>,
    last_exit_code: i32? = null,
    max_blocks: usize = MAX_COMMAND_BLOCKS,

    static fn init(alloc: std.mem.Allocator): CommandBlockHistory {
        return CommandBlockHistory{
            blocks: ManagedVec<PromptBlock>.init(alloc),
            cwd_pool: OwnedBytes.init(alloc),
            current_cwd: OwnedBytes.init(alloc),
            current_title: OwnedBytes.init(alloc),
            current_icon_title: OwnedBytes.init(alloc),
            title_stack_data: OwnedBytes.init(alloc),
            title_stack_spans: ManagedVec<TitleSpan>.init(alloc),
        };
    }

    ~init() {
        _.blocks.~init();
        _.cwd_pool.~init();
        _.current_cwd.~init();
        _.current_title.~init();
        _.current_icon_title.~init();
        _.title_stack_data.~init();
        _.title_stack_spans.~init();
    }

    fn clear(*_) {
        _.blocks.clearRetainingCapacity();
        _.cwd_pool.clearRetainingCapacity();
        _.last_exit_code = null;
    }

    fn count(): usize {
        return _.blocks.length();
    }

    fn cwd(): []const u8 {
        return _.current_cwd.asSlice();
    }

    fn title(): []const u8 {
        return _.current_title.asSlice();
    }

    fn iconTitle(): []const u8 {
        return _.current_icon_title.asSlice();
    }

    fn lastExitCode(): i32? {
        return _.last_exit_code;
    }

    fn setCwd(*_, new_cwd: []const u8): bool ! RaiiColError {
        if (std.mem.eql(u8, _.current_cwd.asSlice(), new_cwd)) return false;
        _.current_cwd.clearRetainingCapacity();
        _.current_cwd.appendSlice(new_cwd)?;
        return true;
    }

    fn setTitle(*_, new_title: []const u8, set_window: bool, set_icon: bool): bool ! RaiiColError {
        let changed = false;
        if (set_window && !std.mem.eql(u8, _.current_title.asSlice(), new_title)) {
            _.current_title.clearRetainingCapacity();
            _.current_title.appendSlice(new_title)?;
            changed = true;
        }
        if (set_icon && !std.mem.eql(u8, _.current_icon_title.asSlice(), new_title)) {
            _.current_icon_title.clearRetainingCapacity();
            _.current_icon_title.appendSlice(new_title)?;
            changed = true;
        }
        return changed;
    }

    /// Pushes current window title onto the XTWINOPS CSI 22 stack (bounded to 64 entries).
    fn pushTitle(*_): void ! RaiiColError {
        if (_.title_stack_spans.length() >= 64) return;
        const cur = _.current_title.asSlice();
        const off = _.title_stack_data.length();
        _.title_stack_data.appendSlice(cur)?;
        _.title_stack_spans.push(TitleSpan{ offset: off, len: cur.len })?;
    }

    /// Pops window title from the XTWINOPS CSI 23 stack, returning whether title changed.
    fn popTitle(*_): bool ! RaiiColError {
        const sp = _.title_stack_spans.pop() ?? return false;
        const data = _.title_stack_data.asSlice();
        const restored = if (sp.offset + sp.len <= data.len) data[sp.offset..sp.offset + sp.len] else &.{};
        const changed = !std.mem.eql(u8, _.current_title.asSlice(), restored);
        _.current_title.clearRetainingCapacity();
        _.current_title.appendSlice(restored)?;
        _.title_stack_data.truncate(sp.offset);
        return changed;
    }

    /// Records an OSC-133 prompt mark at `(abs_row, col)` at monotonic timestamp `now_ns`.
    fn recordMark(*_, ev: Osc133Event, abs_row: u64, col: u64, now_ns: u64): void ! RaiiColError {
        switch (ev.kind) {
            .None => { return; },
            .PromptStart => {
                // Close any unfinished prior block at the row before this prompt.
                const n = _.blocks.length();
                if (n > 0) {
                    const last = _.blocks.asSlice()[n - 1];
                    if (last.end_row == null) {
                        _.blocks.asMutSlice()[n - 1].end_row = if (abs_row > 0) (abs_row - 1) else 0;
                    }
                }
                if (_.blocks.length() >= _.max_blocks) {
                    * = _.blocks.orderedRemove(0);
                }
                const cwd_slice = _.current_cwd.asSlice();
                let cwd_off: usize = 0;
                let cwd_len: usize = 0;
                if (cwd_slice.len > 0) {
                    cwd_off = _.cwd_pool.length();
                    cwd_len = cwd_slice.len;
                    _.cwd_pool.appendSlice(cwd_slice)?;
                }
                _.blocks.push(PromptBlock{
                    prompt_row: abs_row,
                    prompt_col: col,
                    status: PromptStatus.Pending,
                    started_at_ns: now_ns,
                    cwd_offset: cwd_off,
                    cwd_len: cwd_len,
                })?;
            },
            .CommandStart => {
                const n = _.blocks.length();
                if (n > 0) {
                    let s = _.blocks.asMutSlice();
                    s[n - 1].cmd_start_row = abs_row;
                    s[n - 1].cmd_start_col = col;
                }
            },
            .OutputStart => {
                const n = _.blocks.length();
                if (n > 0) {
                    let s = _.blocks.asMutSlice();
                    s[n - 1].output_start_row = abs_row;
                    s[n - 1].status = PromptStatus.Running;
                    s[n - 1].started_at_ns = now_ns;
                }
            },
            .CommandEnd => {
                const n = _.blocks.length();
                const status = if (code := ev.exit_code) (if (code == 0) PromptStatus.Ok else PromptStatus.Failed) else PromptStatus.Ok;
                if (code := ev.exit_code) {
                    _.last_exit_code = code;
                }
                if (n > 0) {
                    let s = _.blocks.asMutSlice();
                    s[n - 1].end_row = abs_row;
                    s[n - 1].exit_code = ev.exit_code;
                    s[n - 1].status = status;
                    s[n - 1].finished_at_ns = now_ns;
                }
            },
        }
    }

    /// Prunes prompt blocks evicted off the top of scrollback (`min_abs_row`).
    fn pruneBefore(*_, min_abs_row: u64) {
        let drop_cnt: usize = 0;
        const sl = _.blocks.asSlice();
        while (drop_cnt < sl.len) : (drop_cnt += 1) {
            const b = sl[drop_cnt];
            const end_r = b.end_row ?? b.prompt_row;
            if (end_r >= min_abs_row) break;
        }
        if (drop_cnt > 0) {
            let k: usize = 0;
            while (k < drop_cnt) : (k += 1) {
                * = _.blocks.orderedRemove(0);
            }
        }
    }

    /// Shifts stored absolute row coordinates after scrollback reflow or trimming.
    fn shiftRows(*_, delta_sub: u64) {
        let sl = _.blocks.asMutSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            sl[i].prompt_row = if (sl[i].prompt_row > delta_sub) (sl[i].prompt_row - delta_sub) else 0;
            if (r := sl[i].cmd_start_row) {
                sl[i].cmd_start_row = if (r > delta_sub) (r - delta_sub) else 0;
            }
            if (r := sl[i].output_start_row) {
                sl[i].output_start_row = if (r > delta_sub) (r - delta_sub) else 0;
            }
            if (r := sl[i].end_row) {
                sl[i].end_row = if (r > delta_sub) (r - delta_sub) else 0;
            }
        }
    }

    /// Returns the block whose prompt or output spans `abs_row`, if any.
    fn blockAtRow(abs_row: u64): PromptBlock? {
        const sl = _.blocks.asSlice();
        let i: usize = sl.len;
        while (i > 0) {
            i -= 1;
            if (sl[i].containsRow(abs_row)) return sl[i];
        }
        return null;
    }

    /// Returns the saved CWD snapshot for `block`.
    fn blockCwd(block: PromptBlock): []const u8 {
        const pool = _.cwd_pool.asSlice();
        if (block.cwd_len == 0 || block.cwd_offset + block.cwd_len > pool.len) return &.{};
        return pool[block.cwd_offset..block.cwd_offset + block.cwd_len];
    }

    /// Finds the previous prompt start row strictly before `current_top_row`.
    fn jumpPrevPrompt(current_top_row: u64): u64? {
        const sl = _.blocks.asSlice();
        let i: usize = sl.len;
        while (i > 0) {
            i -= 1;
            if (sl[i].prompt_row < current_top_row) {
                return sl[i].prompt_row;
            }
        }
        return null;
    }

    /// Finds the next prompt start row strictly after `current_top_row`.
    fn jumpNextPrompt(current_top_row: u64): u64? {
        const sl = _.blocks.asSlice();
        let i: usize = 0;
        while (i < sl.len) : (i += 1) {
            if (sl[i].prompt_row > current_top_row) {
                return sl[i].prompt_row;
            }
        }
        return null;
    }

    /// Navigates by signed `dir` (`< 0` previous prompt, `> 0` next prompt).
    fn jumpPrompt(current_top_row: u64, dir: i64): u64? {
        if (dir < 0) return _.jumpPrevPrompt(current_top_row);
        if (dir > 0) return _.jumpNextPrompt(current_top_row);
        return null;
    }

    fn allBlocks(): []const PromptBlock {
        return _.blocks.asSlice();
    }
}

pub struct TitleSpan {
    offset: usize = 0,
    len: usize = 0,
}

// ============================================================================
// OSC-7 / OSC-9;9 CWD Decoder (Strict Control-Char & UTF-8 Validation)
// ============================================================================

fn hexNib(b: u8): u8? {
    if (b >= 48 && b <= 57) return b - 48;
    if (b >= 65 && b <= 70) return (b - 65) + 10;
    if (b >= 97 && b <= 102) return (b - 97) + 10;
    return null;
}

/// Decodes an OSC-7 `file://host/path` URI or OSC-9;9 plain path into `out`,
/// rejecting NUL, ASCII control bytes, and invalid UTF-8 sequences.
pub fn decodeOscCwdInto(raw: []const u8, out: *OwnedBytes): bool ! RaiiColError {
    out.clearRetainingCapacity();
    if (raw.len == 0) return false;
    const is_file_uri = raw.len >= 7
        && asciiLowerByte(raw[0]) == 102
        && asciiLowerByte(raw[1]) == 105
        && asciiLowerByte(raw[2]) == 108
        && asciiLowerByte(raw[3]) == 101
        && raw[4] == 58 && raw[5] == 47 && raw[6] == 47;

    if (!is_file_uri) {
        let i: usize = 0;
        while (i < raw.len) : (i += 1) {
            if (raw[i] < 32 || raw[i] == 127) return false;
        }
        out.appendSlice(raw)?;
        return true;
    }

    let slash: usize = raw.len;
    let i: usize = 7;
    while (i < raw.len) : (i += 1) {
        if (raw[i] == 47) {
            slash = i;
            break;
        }
    }
    if (slash >= raw.len) {
        out.appendByte(47)?;
        return true;
    }

    let j: usize = slash;
    while (j < raw.len) {
        const b = raw[j];
        if (b < 32 || b == 127) {
            out.clearRetainingCapacity();
            return false;
        }
        if (b == 37 && j + 2 < raw.len) {
            if (hi := hexNib(raw[j + 1])) {
                if (lo := hexNib(raw[j + 2])) {
                    const dec_b: u8 = (hi << 4) | lo;
                    if (dec_b < 32 || dec_b == 127) {
                        out.clearRetainingCapacity();
                        return false;
                    }
                    out.appendByte(dec_b)?;
                    j += 3;
                    continue;
                }
            }
        }
        out.appendByte(b)?;
        j += 1;
    }
    if (!std.unicode.utf8ValidateSlice(out.asSlice())) {
        out.clearRetainingCapacity();
        return false;
    }
    return true;
}
