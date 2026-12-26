# `@cap/vcs-snapshot`

Pure-CP Strict-RAII VCS worktree lifecycle manager and Zstd wire-frame incremental workspace snapshot & point-in-time rollback engine for Dux / Capdux Container runtimes.

## Features

- **Worktree & Branch Lifecycle (`VcsWorktreeManager`)**: Path canonicalization with traversal rejection, strategy registry (`Git`, `Copy`, `Virtual`), branch protection, and dirty/locked worktree safeguards.
- **`.gitignore` Matcher (`GitIgnoreMatcher`)**: Supports comments, `!` negation, trailing `/` directory-only rules, leading `/` anchored rules, `*`, `?`, and `**` globstar matching.
- **Unified & Git Diff Engine**: LCS-based unified diff generator (`generateUnifiedDiff`, `generateGitDiff`), patch line counter (`countPatchLines`), file path extractor (`extractFileFromPatchChunk`), and multi-file patch splitter (`splitGitPatch`).
- **File Change Status Tracker (`FileStatusTracker`)**: Tracks `Added` / `Modified` / `Deleted` / `Unchanged` deltas between baseline and working trees with optional `.gitignore` filtering.
- **Zstd Workspace Snapshot Engine (`WorkspaceSnapshotEngine`)**: Deterministic binary workspace archive + `cap:pack` Zstd compression + wire framing (`extractSnapshotPayload`), point-in-time `restoreSnapshot`, `diffSnapshots`, `diffAgainstWorkspace`, and retention/grace `sweep`.

## Usage

```cp
import {
    VcsWorktreeManager,
    GitIgnoreMatcher,
    FileStatusTracker,
    WorkspaceSnapshotEngine,
} from "@cap/vcs-snapshot";
```

## Testing

```bash
cap test cap/test/testCapcodeUpstreamPartB2.cp
```
