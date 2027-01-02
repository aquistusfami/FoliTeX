# Terminal sessions and automatic Windows updates

The bottom panel has one Terminal tab. A session is either a shell opened by
FoliTeX or a coding-agent CLI opened by FoliTeX. The terminal backend supplies
the widget and its process lifetime. A session records its kind, label, and
starting directory independently of the window's current workspace.

## Terminal interaction

- The Terminal tab opens the default shell on first use. **+** opens another
  shell. The adjacent menu lists available shells and detected coding agents.
- Show the session list on the right when at least two sessions exist. The
  session selected there is the target of the close button. Hiding the panel
  leaves its sessions running.
- Remove a shell session on exit. Keep an exited agent's entry and offer
  **Restart**. Restart uses the session's recorded working directory.
- Keep **Open in terminal** as the external fallback for macOS and builds
  without an embedded backend. External terminal windows manage their own
  lifecycle.
- Keep Ctrl+` for focusing or hiding Terminal. Ctrl+Shift+` opens a new shell,
  and Ctrl+Shift+5 splits the view into two side-by-side panes. Handle Qt's
  shifted key forms, including `Key_AsciiTilde`. Ctrl+PgUp and Ctrl+PgDown stay
  with their existing actions.

## Agent routing and process lifetime

- Send application-generated prompts only to sessions created as agents by
  FoliTeX. Typing a CLI command into a shell does not change that session's kind.
- Use the most recently used active agent session. When none is running, start
  the last selected agent from the existing `agent` preference, with the
  established installed-agent fallback. Calculate relative paths using the
  destination session's starting directory. Pin the destination when forming
  the prompt.
- Save modified source files and emit `starting` for the existing checkpoint
  path before starting an agent or delivering a prompt. Keep initial Windows
  `.cmd`/`.bat` prompts on the clipboard and pass only the shim to its launcher.
- Stop only the selected embedded session and its descendants. Each Windows
  session owns its own ConPTY job. The Unix backend must clean up its own
  session without targeting unrelated processes or other terminals.

## Windows portable updates

- With **Check for updates daily** enabled, check in the background at startup
  when due and at daily intervals while FoliTeX remains open. Enabling the
  setting kicks off a check. When GitHub offers a compatible update, download
  and stage it in the background through the existing validated updater.
- After signature, hash, and package checks pass, show a compact
  **Restart to update** button at the upper right above the PDF toolbar. The
  button uses the same restart and save guard as manual updates. Keep it hidden
  while checking, downloading, or on failure. Never restart automatically.
- Keep the manual **Check for updates** flow. Disabling daily updates stops
  scheduled checks. The Help dialog still reports status and errors and can
  restart a staged update.

## Pull requests and acceptance

1. Extract `TerminalSession` launch and stop from the existing terminal panel.
   Keep both tabs and current behavior. Leave `winterminal.*` unchanged.
2. Unify the tabs and add session management and prompt routing. Update the
   guide, architecture, changelog, and CI. Test shell isolation, agent recency,
   working directories across workspace changes, and per-session cleanup.
3. Add side-by-side splitting with `QSplitter`, including keyboard shortcut and
   close behavior. Keep the same session types and routing rules.
4. Ship Windows automatic staging as an independent PR. Test opt-in and manual
   transitions, verified staging, and the restart affordance using fixtures
   rather than a live release or external agent.

Dragging sessions, detaching windows, editor-area terminals, session restore,
and user-defined shell profiles are out of scope.
