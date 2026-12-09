// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "Daemon.hxx"
#include "fs/AllocatedPath.hxx"
#include "io/FileDescriptor.hxx"
#include "lib/fmt/RuntimeError.hxx"
#include "lib/fmt/SystemError.hxx"
#include "util/SpanCast.hxx"

#include <cerrno>
#include <cstdlib>
#include <string>
#include <unistd.h>

#include <fcntl.h>
#include <sys/stat.h>
#include <sys/wait.h>

static AllocatedPath pid_path = nullptr;

void
DaemonInit(AllocatedPath &&pid_file) noexcept
{
	pid_path = std::move(pid_file);
}

/**
 * Write the PID to the configured PID file.
 * Throws on error.
 */
static void
WritePidFile()
{
	if (pid_path.IsNull())
		return;

	const std::string narrow = pid_path.ToUTF8();
	const pid_t pid = getpid();
	const std::string content = std::to_string(pid) + "\n";

	/* atomic write: write to a temporary file, then rename */
	const std::string tmp_path = narrow + ".tmp";

	int fd = open(tmp_path.c_str(), O_WRONLY | O_CREAT | O_TRUNC | O_CLOEXEC,
		      0644);
	if (fd < 0)
		throw FmtErrno("Failed to create PID file {:?}", tmp_path);

	const char *p = content.data();
	size_t remaining = content.size();
	while (remaining > 0) {
		ssize_t n = write(fd, p, remaining);
		if (n < 0) {
			(void)errno;
			close(fd);
			unlink(tmp_path.c_str());
			throw FmtErrno("Failed to write PID file {:?}", tmp_path);
		}
		p += n;
		remaining -= n;
	}

	close(fd);

	if (rename(tmp_path.c_str(), narrow.c_str()) < 0) {
		(void)errno;
		unlink(tmp_path.c_str());
		throw FmtErrno("Failed to install PID file {:?}", narrow);
	}
}

static void
RemovePidFile() noexcept
{
	if (!pid_path.IsNull())
		unlink(pid_path.c_str());
}

/**
 * Write end of the synchronisation pipe.  Set by DaemonBegin() in
 * the grandchild (daemon) process, consumed by DaemonCommit().
 * -1 means "not daemonizing" or "already notified".
 */
static int notify_fd = -1;

/**
 * Redirect stdin and stdout to /dev/null in the daemon process.
 * Stderr is left untouched so logging to stderr still works.
 */
static void
RedirectStdio() noexcept
{
	int fd = open("/dev/null", O_RDWR | O_CLOEXEC);
	if (fd < 0)
		return;

	if (dup2(fd, STDIN_FILENO) < 0) {
		/* ignore */
	}

	if (dup2(fd, STDOUT_FILENO) < 0) {
		/* ignore */
	}

	if (fd > STDOUT_FILENO)
		close(fd);
}

void
DaemonBegin(bool detach)
{
	if (!detach)
		return;

	/* release the current working directory so it doesn't block
	   unmounts */
	if (chdir("/") < 0)
		throw FmtErrno("Failed to change to root directory");

	/* create a synchronisation pipe */
	FileDescriptor parent_r, child_w;
	if (!FileDescriptor::CreatePipe(parent_r, child_w))
		throw MakeErrno("pipe() failed");

	child_w.EnableCloseOnExec();

	/* ---- first fork: detach from the session ---- */
	pid_t pid1 = fork();
	if (pid1 < 0)
		throw MakeErrno("fork() #1 failed");

	if (pid1 > 0) {
		/* ---- original parent ---- */
		child_w.Close();

		/* wait for the readiness notification */
		int result;
		ssize_t n = parent_r.Read(ReferenceAsWritableBytes(result));
		parent_r.Close();

		if (n == sizeof(result)) {
			/* clean notification received */
			if (result == 0)
				_exit(EXIT_SUCCESS);
			_exit(result);
		}

		/* Read failed — the child died before writing;
		   reap it and exit with failure */
		int status;
		waitpid(pid1, &status, 0);

		if (WIFSIGNALED(status))
			_exit(EXIT_FAILURE);

		_exit(WEXITSTATUS(status));
	}

	/* ---- first child (intermediate) ---- */

	/* create a new session, lose the controlling terminal */
	if (setsid() < 0)
		_exit(EXIT_FAILURE);

	/* ---- second fork: orphan the grandchild ---- */
	pid_t pid2 = fork();
	if (pid2 < 0)
		_exit(EXIT_FAILURE);

	if (pid2 > 0) {
		/* intermediate process exits immediately; the orphaned
		   grandchild is adopted by init */
		_exit(EXIT_SUCCESS);
	}

	/* ---- grandchild: the actual daemon process ---- */
	parent_r.Close();

	/* redirect stdin/stdout to /dev/null so no accidental
	   terminal interactions occur */
	RedirectStdio();

	/* store the write end for DaemonCommit */
	notify_fd = child_w.Steal();
}

void
DaemonCommit()
{
	/* write PID file first (may throw) */
	WritePidFile();

	/* notify the original parent that we're ready */
	if (notify_fd >= 0) {
		static constexpr int ok = 0;
		FileDescriptor fd(notify_fd);
		(void)fd.Write(ReferenceAsBytes(ok));
		fd.Close();
		notify_fd = -1;
	}
}

void
DaemonFinish() noexcept
{
	RemovePidFile();
}
