// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#ifndef MPD_DAEMON_HXX
#define MPD_DAEMON_HXX

class AllocatedPath;

/**
 * Initialise the daemonizer: store the path to the PID file.
 * May be called with a null path to disable PID file management.
 */
void
DaemonInit(AllocatedPath &&pid_file) noexcept;

/**
 * Begin daemonization.  If #detach is true, fork to the background
 * via double-fork + setsid + pipe synchronisation.  The parent waits
 * until the child signals readiness (via DaemonCommit()) or fails.
 *
 * If #detach is false, this is a no-op (foreground mode).
 *
 * Throws std::runtime_error on error.
 */
void
DaemonBegin(bool detach);

/**
 * Signal the parent process (if daemonizing) that initialisation
 * completed successfully, and write the PID file.
 *
 * Throws std::runtime_error on error.
 */
void
DaemonCommit();

/**
 * Cleanup: remove the PID file.
 */
void
DaemonFinish() noexcept;

#endif
