// Type definitions for CP

import { ExitStatus, SIGHUP, SIGINT, SIGQUIT, SIGABRT, SIGKILL, SIGUSR1, SIGUSR2, SIGPIPE, SIGALRM, SIGTERM, SIGCONT, SIGSTOP, sendSignalRaw } from "../../shared-child/src/index.cp";
import { EnvNameString, EnvEntry, EnvMap, dotifyRelativeExePath, canonicalizeExePathForDir, validateExecutablePath } from "./env_name.cp";
import { Output, WaitModeKind, WaitMode, ExpressionStatus, pipeStatusPrecedence, IoValueKind, IoValue, PipePair, openPipeProtected, openDevNull, openFileRead, openFileWrite, readAllFd, writeAllFdIgnoreBrokenPipe, BeforeSpawnFn, OutputCaptureContext, IoContext } from "./io_ctx.cp";
import { exitStatusFromWaitStatus, ChildHandle, monotonicNowNs, spawnChildWithContext, HandleInnerKind, HandleNode, Handle, ReaderHandle, StdinWriterTask } from "./handle.cp";
import { IoModifierKind, ExpressionKind, ExprNode, Expression, cmd } from "./expression.cp";
