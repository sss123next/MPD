// SPDX-License-Identifier: GPL-2.0-or-later
// Copyright The Music Player Daemon Project

#include "unix/Daemon.hxx"
#include "fs/AllocatedPath.hxx"
#include "lib/fmt/SystemError.hxx"

#include <cerrno>
#include <cstdlib>
#include <cstdio>
#include <string>
#include <unistd.h>

#include <windows.h>
#include <fcntl.h>
#include <sys/stat.h>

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
	const int pid = static_cast<int>(GetCurrentProcessId());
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

void
DaemonBegin(bool detach)
{
	/* Windows doesn't support daemonization (fork/setsid);
	   run in foreground regardless of --daemon flag */
	(void)detach;
}

void
DaemonCommit()
{
	WritePidFile();
}

void
DaemonFinish() noexcept
{
	RemovePidFile();
}
